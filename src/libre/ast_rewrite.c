/*
 * Copyright 2019-2020 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <string.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <limits.h>

#include <fsm/fsm.h>
#include <fsm/bool.h>
#include <fsm/query.h>

#include <re/re.h>

#include "ast.h"
#include "ast_analysis.h"
#include "ast_compile.h"

#if defined(__GNUC__) || defined(__clang__)
#define mul_overflow __builtin_umul_overflow
#else
static int
mul_overflow(unsigned x, unsigned y, unsigned *res)
{
	*res = x * y;
	return y != 0 && x != *res / y;
}
#endif

static int
cmp(const void *_a, const void *_b)
{
	const struct ast_expr *a = * (const struct ast_expr * const *) _a;
	const struct ast_expr *b = * (const struct ast_expr * const *) _b;

	return ast_expr_cmp(a, b);
}

static int
cmp_uintptr_desc(const void *pa, const void *pb)
{
	const uintptr_t a = *(const uintptr_t *)pa;
	const uintptr_t b = *(const uintptr_t *)pb;
	return a < b ? 1 : a > b ? -1 : 0;
}

static int
contains_child(struct ast_expr **child, struct ast_expr **children, size_t count)
{
	return bsearch(child, children, count, sizeof(children[0]), cmp_uintptr_desc) != NULL;
}

/*
 * AST analysis computes AST_FLAG_NULLABLE for deep nullability
 * (including subtrees of children), but our rewriting runs before
 * analysis annotates the tree.
 *
 * I had thought that we only need shallow analysis here, because
 * we're always using this after recurring depth-first rewriting
 * as we go. So we know if any subtrees of children were rewritable,
 * they will have been rewritten already by the time we're looking
 * at them for our current pass. That's true, but it doesn't account
 * for e.g. /a?b?/ which is a concat of two nullable children which
 * aren't individually rewritten to AST_EXPR_EMPTY.
 *
 * This is a long-winded way of saying that nullable doesn't mean
 * the same thing as empty.
 *
 * We're conservative about this: it's always okay to decline
 * to rewrite a subtree. Which means it's always okay to say
 * something is not nullable when we're not sure.
 *
 * XXX: this is expensive for nested repeats because we first rewrite
 * an outer repeat's operand, which means rewriting the inner repeat
 * as part of the depth-first traversal, and that includes the walk
 * to find nullability. We already do the same nullability walk when
 * rewriting for the inner repeat's operand. We could first annotate
 * the tree in the style of the AST analysis with AST_FLAG_NULLABLE,
 * but i don't want to mix the analysis-style flag annotation during
 * rewriting, I think it's confusing having to take flags into account
 * for unrelated transformations.
 */
// TODO: move out to ast_expr.c
int
ast_expr_is_nullable(const struct ast_expr *n)
{
	switch (n->type) {
		size_t i;

	case AST_EXPR_EMPTY:
		return 1;

	case AST_EXPR_CONCAT:
		for (i = 0; i < n->u.concat.count; i++) {
			if (!ast_expr_is_nullable(n->u.concat.n[i])) {
				return 0;
			}
		}
		return 1;

	case AST_EXPR_ALT:
		for (i = 0; i < n->u.alt.count; i++) {
			if (ast_expr_is_nullable(n->u.alt.n[i])) {
				return 1;
			}
		}
		return 0;

	case AST_EXPR_LITERAL:
	case AST_EXPR_CODEPOINT:
		return 0;

	case AST_EXPR_REPEAT:
		return n->u.repeat.min == 0 || ast_expr_is_nullable(n->u.repeat.e);

	case AST_EXPR_GROUP:
		/* TODO: not for capturing groups */
		return ast_expr_is_nullable(n->u.group.e);

	case AST_EXPR_ANCHOR:
		/* anchors consume no input but only match in context,
		 * so e.g. (?:^a?){2} is treated as not nullable */
		return 0;

	case AST_EXPR_SUBTRACT:
		/*
		 * TODO: we could expr_compile() to find out. Alternately:
		 * Classify definitely-yes/definitely-not/maybe-nullable and:
		 *  - n is definitely nullable if
		 *        n->u.subtract.a is definitely nullable
		 *    and n->u.subtract.b is definitely not nullable
		 *  - n is definitely not nullable if
		 *        n->u.subtract.a is definitely not nullable
		 *     or n->u.subtract.b is definitely nullable
		 */
		return 0;

	case AST_EXPR_RANGE:
	case AST_EXPR_TOMBSTONE:
		return 0;

	default:
		assert(!"unreached");
		abort();
	}
}

static int
deduplicate_alt(struct ast_expr_pool **poolp, struct ast_expr *n)
{
	assert(n->type == AST_EXPR_ALT);
	assert(n->u.alt.count > 1);

	/* create a copy of the nodes, sorted by ast_expr_cmp */
	struct ast_expr **child_cp = calloc(n->u.alt.count, sizeof(n->u.alt.n[0]));
	if (child_cp == NULL) {
		return 0;
	}
	for (size_t i = 0; i < n->u.alt.count; i++) {
		child_cp[i] = n->u.alt.n[i];
	}
	qsort(child_cp, n->u.alt.count, sizeof *n->u.alt.n, cmp);

	/* free all but the first of each consecutive node that compares equal */
	size_t last_distinct = 0;
	for (size_t i = 1; i < n->u.alt.count; i++) {
		if (ast_expr_cmp(child_cp[last_distinct], child_cp[i]) == 0) {
			ast_expr_free(*poolp, child_cp[i]);
			child_cp[i] = NULL;
		} else {
			last_distinct = i;
		}
	}

	/* sort by pointer, since now we only care about pointer equality.
	 * sort descending, so all NULLs move to the end. */
	size_t surviving_count = n->u.alt.count;
	qsort(child_cp, surviving_count, sizeof(child_cp[0]), cmp_uintptr_desc);

	while (surviving_count > 0 && child_cp[surviving_count - 1] == NULL) {
		surviving_count--;
	}

	/* preserving order of the original child node array, shift them down
	 * to discard any node that no longer appears in child_cp[]. */
	size_t src = 0;
	size_t dst = 0;
	while (src < n->u.alt.count) {
		struct ast_expr *child = n->u.alt.n[src];
		assert(child != NULL);

		if (contains_child(&n->u.alt.n[src], child_cp, surviving_count)) {
			assert(dst <= src);
			if (dst != src) {
				n->u.alt.n[dst] = child;
			}
			dst++;	/* keep */
		}
		src++;
	}

	/* update the count to how many remain */
	n->u.alt.count = dst;
	free(child_cp);

	return 1;
}

static struct fsm *
compile_subexpr(struct ast_expr *e, const struct fsm_alloc *alloc,
	enum re_flags flags)
{
	struct fsm *fsm;
	struct ast ast;

	/*
	 * We're compiling these expressions in isolation just for sake of
	 * set subtraction. In general we wouldn't know if these nodes inherit
	 * any flags from the parent (since we haven't yet run analysis for
	 * the parent node and its ancestors).
	 *
	 * However we do need to run ast_analysis() for sake of possible anchors
	 * (and whatever other complexities) within general sub-expressions,
	 * and so we provide flags as if these are top-level nodes.
	 *
	 * We're compiling implicitly anchored, just because it makes for
	 * simpler FSM.
	 */

	/* we're just setting these temporarily for sake of ast_analysis() */
	e->flags = AST_FLAG_FIRST | AST_FLAG_LAST;

	ast.expr = e;

	if (ast_analysis(&ast, flags) != AST_ANALYSIS_OK) {
		return 0;
	}

	fsm = ast_compile(&ast, flags | RE_ANCHORED, alloc, NULL);
	if (fsm == NULL) {
		return 0;
	}

	e->flags = 0x0;

	return fsm;
}

static int
rewrite_concat(struct ast_expr_pool **poolp, struct ast_expr *n)
{
	static const struct ast_expr zero;
	size_t i;

	assert(n != NULL);
	assert(n->type == AST_EXPR_CONCAT);
	assert(n->flags == 0x0);

	/* a tombstone here means the entire concatenation is a tombstone */
	for (i = 0; i < n->u.concat.count; i++) {
		if (n->u.concat.n[i]->type == AST_EXPR_TOMBSTONE) {
			goto tombstone;
		}
	}

	/* remove empty children; these have no semantic effect */
	for (i = 0; i < n->u.concat.count; ) {
		if (n->u.concat.n[i]->type == AST_EXPR_EMPTY) {
			ast_expr_free(*poolp, n->u.concat.n[i]);

			if (i + 1 < n->u.concat.count) {
				memmove(&n->u.concat.n[i], &n->u.concat.n[i + 1],
					(n->u.concat.count - i - 1) * sizeof *n->u.concat.n);
			}

			n->u.concat.count--;
			continue;
		}

		i++;
	}

	/* Fold in concat children; these have to be in-situ, because order matters */
	for (i = 0; i < n->u.concat.count; ) {
		if (n->u.concat.n[i]->type == AST_EXPR_CONCAT) {
			struct ast_expr *dead = n->u.concat.n[i];
			size_t req_count;

			/* because of depth-first simplification */
			assert(dead->u.concat.count >= 1);

			req_count = n->u.concat.count + dead->u.concat.count - 1;

			if (n->u.concat.alloc < req_count) {
				void *tmp;

				tmp = realloc(n->u.concat.n, req_count * sizeof *n->u.concat.n);
				if (tmp == NULL) {
					return 0;
				}

				n->u.concat.n = tmp;

				n->u.concat.alloc = req_count;
			}

			if (i + 1 < n->u.concat.count) {
				memmove(&n->u.concat.n[i + dead->u.concat.count], &n->u.concat.n[i + 1],
					(n->u.concat.count - i - 1) * sizeof *n->u.concat.n);
			}

			memcpy(&n->u.concat.n[i], dead->u.concat.n,
				dead->u.concat.count * sizeof *dead->u.concat.n);

			n->u.concat.count--;
			n->u.concat.count += dead->u.concat.count;

			dead->u.concat.count = 0;
			ast_expr_free(*poolp, dead);

			continue;
		}

		i++;
	}

	/* Remove consecutive redundant anchors */
	for (i = 0; i < n->u.concat.count; i++) {
		size_t j;

		if (n->u.concat.n[i]->type == AST_EXPR_ANCHOR) {
			enum ast_anchor_type atype;

			atype = n->u.concat.n[i]->u.anchor.type;
			j = i + 1;
			while (j < n->u.concat.count) {
				struct ast_expr *child;
				size_t end;

				child = n->u.concat.n[j];
				if (child->type != AST_EXPR_ANCHOR) {
					break;
				}

				if (child->u.anchor.type != atype) {
					break;
				}

				for (end = i + 1; end < n->u.concat.count; end++) {
					if (n->u.concat.n[end]->type != AST_EXPR_ANCHOR) {
						break;
					}

					if (n->u.concat.n[end]->u.anchor.type != atype) {
						break;
					}

					ast_expr_free(*poolp, n->u.concat.n[end]);
				}

				if (end > i + 1) {
					memmove(&n->u.concat.n[i + 1], &n->u.concat.n[end],
						(n->u.concat.count - end) * sizeof *n->u.concat.n);
					n->u.concat.count -= end - (i + 1);
				}

				/* does not increment j, either loop iteration breaks
				 * or the current node is deleted and the rest shift down. */
			}
		}
	}

	if (n->u.concat.count == 0) {
		free(n->u.concat.n);
		n->u.concat.n = NULL;

		goto empty;
	}

	if (n->u.concat.count == 1) {
		void *p = n->u.concat.n;
		struct ast_expr *q = n->u.concat.n[0];
		*n = *q;
		*q = zero;
		free(p);
		return 1;
	}

	return 1;

empty:

	n->type = AST_EXPR_EMPTY;

	return 1;

tombstone:

	for (i = 0; i < n->u.concat.count; i++) {
		ast_expr_free(*poolp, n->u.concat.n[i]);
	}

	free(n->u.concat.n);
	n->u.concat.n = NULL;

	n->type = AST_EXPR_TOMBSTONE;

	return 1;
}

static int
rewrite_alt(struct ast_expr_pool **poolp, struct ast_expr *n)
{
	static const struct ast_expr zero;
	size_t i;

	assert(n != NULL);
	assert(n->type == AST_EXPR_ALT);
	assert(n->flags == 0x0);

	/*
	 * Empty children do have a semantic effect; for dialects with anchors,
	 * they affect the anchoring. So we cannot remove those in general here.
	 */
	/* TODO: multiple redundant empty nodes can be removed though, leaving just one */
	/* TODO: we should be able to use ast_expr_is_nullable for this too */

	/* Fold in alt children; these do not have to be in-situ, because
	 * order doesn't matter here. But we do it anyway to be tidy.
	 * We can only do this when the child's flags match the alt node. */
	for (i = 0; i < n->u.alt.count; ) {
		if (n->u.alt.n[i]->re_flags != n->re_flags) {
			i++;
			continue;
		}

		if (n->u.alt.n[i]->type == AST_EXPR_ALT && n->u.alt.count > 1) {
			struct ast_expr *dead = n->u.alt.n[i];

			/* because of depth-first simplification */
			assert(dead->u.alt.count >= 1);

			if (n->u.alt.alloc < n->u.alt.count + dead->u.alt.count - 1) {
				void *tmp;

				tmp = realloc(n->u.alt.n,
					(n->u.alt.count + dead->u.alt.count - 1) * sizeof *n->u.alt.n);
				if (tmp == NULL) {
					return 0;
				}

				n->u.alt.n = tmp;

				n->u.alt.alloc = n->u.alt.count + dead->u.alt.count - 1;
			}

			if (i + 1 < n->u.alt.count) {
				memmove(&n->u.alt.n[i + dead->u.alt.count], &n->u.alt.n[i + 1],
					(n->u.alt.count - i - 1) * sizeof *n->u.alt.n);
			}

			memcpy(&n->u.alt.n[i], dead->u.alt.n,
				dead->u.alt.count * sizeof *dead->u.alt.n);

			n->u.alt.count--;
			n->u.alt.count += dead->u.alt.count;

			dead->u.alt.count = 0;
			ast_expr_free(*poolp, dead);

			continue;
		}

		i++;
	}

	/*
	 * Formally the language of the alt node itself is not influenced
	 * by a tombstone child, so it can be removed.
	 * So we rewrite xyz|[^\x00-\xff] to just xyz.
	 *
	 * When every child is a tombstone, so is the alt node itself.
	 */
	for (i = 0; i < n->u.alt.count; ) {
		if (n->u.alt.n[i]->type == AST_EXPR_TOMBSTONE) {
			ast_expr_free(*poolp, n->u.alt.n[i]);

			if (i + 1 < n->u.alt.count) {
				memmove(&n->u.alt.n[i], &n->u.alt.n[i + 1],
					(n->u.alt.count - i - 1) * sizeof *n->u.alt.n);
			}

			n->u.alt.count--;
			continue;
		}

		i++;
	}

	if (n->u.alt.count == 0) {
		free(n->u.alt.n);
		n->u.alt.n = NULL;

		goto tombstone;
	}

	/* de-duplicate children */
	if (n->u.alt.count > 1) {
		if (!deduplicate_alt(poolp, n)) {
			return 0;
		}
	}

	if (n->u.alt.count == 0) {
		free(n->u.alt.n);
		n->u.alt.n = NULL;

		goto empty;
	}

	if (n->u.alt.count == 1) {
		void *p = n->u.alt.n;
		struct ast_expr *q = n->u.alt.n[0];
		*n = *q;
		*q = zero;
		free(p);
		return 1;
	}

	return 1;

empty:

	n->type = AST_EXPR_EMPTY;

	return 1;

tombstone:

	n->type = AST_EXPR_TOMBSTONE;

	return 1;
}

static int
rewrite_repeat(struct ast_expr_pool **poolp, struct ast_expr *n)
{
	assert(n != NULL);
	assert(n->type == AST_EXPR_REPEAT);
	assert(n->flags == 0x0);

	if (n->u.repeat.e->type == AST_EXPR_EMPTY) {
		ast_expr_free(*poolp, n->u.repeat.e);

		goto empty;
	}

	/*
	 * Should never be constructed, but just in case.
	 */
	if (n->u.repeat.min == 0 && n->u.repeat.max == 0) {
		ast_expr_free(*poolp, n->u.repeat.e);

		goto empty;
	}

	/*
	 * When the child is nullable, repeats under the minimum can always
	 * be padded out to reach the minimum by matching the empty string.
	 * Formally the language for every n < min, the language of e{n}
	 * is a subset of the language of e{min}, when e is nullable.
	 * So when e is nullable, having a minimum over 0 doesn't actually
	 * change the language for the expression.
	 *
	 * This also helps feed cases into the coverage for folding for nested
	 * repetitions below, because rewriting e.g. (?:a?){2,3} to (?:a?){3}
	 * produces a single block.
	 *
	 * We can't set min = max when max is ubounded, and we arbitrarily
	 * pick a minimum of 0. So we rewrite (?:a?){2,} to (?:a?}{0,}
	 * which is morally (though not structurally) simpler.
	 */
	if (ast_expr_is_nullable(n->u.repeat.e)) {
		if (n->u.repeat.max == AST_COUNT_UNBOUNDED) {
			n->u.repeat.min = 0;
		} else {
			assert(n->u.repeat.min <= n->u.repeat.max);
			n->u.repeat.min = n->u.repeat.max;
		}
	}

	/*
	 * When the child is nullable, repeats of e{0,1} are just e.
	 * That is, the nullability already serves as the min == 0 case.
	 * We rewrote e{0,1} to e{1,1} in the block above.
	 */
	if (n->u.repeat.min == 1 && n->u.repeat.max == 1) {
		struct ast_expr *dead = n->u.repeat.e;

		*n = *n->u.repeat.e;

		dead->type = AST_EXPR_EMPTY;
		ast_expr_free(*poolp, dead);

		return 1;
	}

	/*
	 * Fold together nested repetitions of the form a{h,i}{j,k} where
	 * the result is expressable as a single repetition node a{v,w}.
	 */
	if (n->u.repeat.e->type == AST_EXPR_REPEAT) {
		const struct ast_expr *inner, *outer;
		struct ast_expr *dead;
		unsigned h, i, j, k;
		unsigned v, w;

		inner = n->u.repeat.e;
		outer = n;

		h = inner->u.repeat.min;
		i = inner->u.repeat.max;
		j = outer->u.repeat.min;
		k = outer->u.repeat.max;

		assert(h != AST_COUNT_UNBOUNDED);
		assert(j != AST_COUNT_UNBOUNDED);

		/* Bail out (i.e. with no rewriting) on overflow */
		if (mul_overflow(h, j, &v)) {
			return 1;
		}
		if (i == AST_COUNT_UNBOUNDED || k == AST_COUNT_UNBOUNDED) {
			w = AST_COUNT_UNBOUNDED;
		} else if (mul_overflow(i, k, &w)) {
			return 1;
		}

		/*
		 * a{h,i}{j,k} is equivalent to a{h*j,i*k} iff there are no gaps
		 * between the blocks a{h*m,i*m} for m in j..k inclusive.
		 * Subsequent blocks begin no earlier than the previous one ends,
		 * so only the first two need checking: h*(j+1) <= (i*j)+1.
		 *
		 * This is always true for h <= 1, and for a single block (j == k).
		 * Here we're bailing out for the opposite reason.
		 */
		if (h > 1 && j != k) {
			if (j == 0) {
				return 1;
			}

			if (i != AST_COUNT_UNBOUNDED) {
				unsigned p, q;

				if (j == UINT_MAX) {
					return 1;
				}

				if (mul_overflow(h, j + 1, &p)) {
					return 1;
				}

				if (mul_overflow(i, j, &q)) {
					return 1;
				}

				assert(p > 0);
				if (p - 1 > q) {
					return 1;
				}
			}
		}

		dead = n->u.repeat.e;

		n->u.repeat.min = v;
		n->u.repeat.max = w;
		n->u.repeat.e   = n->u.repeat.e->u.repeat.e;

		dead->type = AST_EXPR_EMPTY;
		ast_expr_free(*poolp, dead);

		return 1;
	}

	/*
	 * A nullable repetition of a tombstone can only match by the nullable
	 * option, which is equivalent to an empty node. A non-nullable
	 * repetition of a tombstone can never match, because that would require
	 * the tombstone to be traversed, so that is equivalent to a tombstone
	 * itself.
	 *
	 * This logic is repeated in a more generally-applicable way during the
	 * AST anchor analysis, to cater for unsatisfiable nodes we don't know
	 * during this rewriting pass yet. I'm keeping the more specific case
	 * here just because it helps with simplifying the tree first.
	 */

	if (n->u.repeat.min == 0 && n->u.repeat.e->type == AST_EXPR_TOMBSTONE) {
		ast_expr_free(*poolp, n->u.repeat.e);

		goto empty;
	}

	if (n->u.repeat.min > 0 && n->u.repeat.e->type == AST_EXPR_TOMBSTONE) {
		ast_expr_free(*poolp, n->u.repeat.e);

		goto tombstone;
	}

	return 1;

empty:

	n->type = AST_EXPR_EMPTY;

	return 1;

tombstone:

	n->type = AST_EXPR_TOMBSTONE;

	return 1;
}

static int
rewrite_subtract(struct ast_expr_pool **poolp, struct ast_expr *n, enum re_flags flags)
{
	int empty;

	assert(n != NULL);
	assert(n->type == AST_EXPR_SUBTRACT);
	assert(n->flags == 0x0);

	/* TODO: If the rhs operand is 00-ff, the result is always empty
	 * (unless RE_UNICODE is set) */

	/* TODO: optimisation for computing subtractions for simple cases here;
	 * this should be possible by walking AST nodes directly (and sorting
	 * alt lists where neccessary) */

	/*
	 * This implementation of subtraction in terms of FSM is fallback for
	 * the general case; we will always want to support subtraction for
	 * arbitrary regular languages in general (as opposed to just the
	 * subsets our dialects currently construct for character classes),
	 * because eventually some dialect may offer an operator for
	 * subtracting arbitrary sub-expressions.
	 *
	 * This is all quite expensive.
	 *
	 * We always need to pass in user-supplied flags, because these
	 * sub-expressions may be written to assume particular flags
	 * (for example subtraction of two case-insensitive sets may depend
	 * on case-insensitity to produce an empty result).
	 *
	 * It's okay to elide the alloc hooks (provided to re_comp)
	 * because we immediately destroy the constructed fsm, q.
	 * So we won't mix up different sources of allocation into the AST.
	 */
	{
		const struct fsm_alloc *alloc = NULL;

		struct fsm *a, *b;
		struct fsm *q;

		a = compile_subexpr(n->u.subtract.a, alloc, flags);
		if (a == NULL) {
			return 0;
		}

		b = compile_subexpr(n->u.subtract.b, alloc, flags);
		if (b == NULL) {
			fsm_free(a);
			return 0;
		}

		q = fsm_subtract(a, b);
		if (q == NULL) {
			return 0;
		}

		empty = fsm_empty(q);

		fsm_free(q);
	}

	if (empty) {
		ast_expr_free(*poolp, n->u.subtract.a);
		ast_expr_free(*poolp, n->u.subtract.b);
		goto tombstone;
	}

	return 1;

tombstone:

	n->type = AST_EXPR_TOMBSTONE;

	return 1;
}

static int
rewrite(struct ast_expr_pool **poolp, struct ast_expr *n, enum re_flags flags)
{
	if (n == NULL) {
		return 1;
	}

	/* flags haven't been set yet */
	assert(n->flags == 0x0);

	switch (n->type) {
		size_t i;

	case AST_EXPR_EMPTY:
		return 1;

	case AST_EXPR_CONCAT:
		for (i = 0; i < n->u.concat.count; i++) {
			if (!rewrite(poolp, n->u.concat.n[i], flags)) {
				return 0;
			}
		}

		return rewrite_concat(poolp, n);

	case AST_EXPR_ALT:
		for (i = 0; i < n->u.alt.count; i++) {
			if (!rewrite(poolp, n->u.alt.n[i], flags)) {
				return 0;
			}
		}

		return rewrite_alt(poolp, n);

	case AST_EXPR_LITERAL:
	case AST_EXPR_CODEPOINT:
		return 1;

	case AST_EXPR_REPEAT:
		if (!rewrite(poolp, n->u.repeat.e, flags)) {
			return 0;
		}

		return rewrite_repeat(poolp, n);

	case AST_EXPR_GROUP:
		if (!rewrite(poolp, n->u.group.e, flags)) {
			return 0;
		}

		if (n->u.group.e->type == AST_EXPR_TOMBSTONE) {
			ast_expr_free(*poolp, n->u.group.e);

			goto tombstone;
		}

		return 1;

	case AST_EXPR_ANCHOR:
		return 1;

	case AST_EXPR_SUBTRACT:
		if (!rewrite(poolp, n->u.subtract.a, flags)) {
			return 0;
		}

		/* If the lhs operand is empty, the result is always empty */
		if (n->u.subtract.a->type == AST_EXPR_EMPTY) {
			ast_expr_free(*poolp, n->u.subtract.a);
			ast_expr_free(*poolp, n->u.subtract.b);

			goto empty;
		}

		if (!rewrite(poolp, n->u.subtract.b, flags)) {
			return 0;
		}

		return rewrite_subtract(poolp, n, flags);

	case AST_EXPR_RANGE:
	case AST_EXPR_TOMBSTONE:
		return 1;

	default:
		assert(!"unreached");
	}

tombstone:

	n->type = AST_EXPR_TOMBSTONE;

	return 1;

empty:

	n->type = AST_EXPR_EMPTY;

	return 1;
}

/*
 * A $ anchor means the same as just \z when it's followed by a \z
 * and nothing between them can consume input. "Followed by" can be
 * via various constructions, with multiple alts and such, as long
 * as every situation ends in a \z, and none can consume input.
 */
static int
rewrite_end_nl(struct ast_expr *n, int z)
{
	switch (n->type) {
		size_t i;

	case AST_EXPR_EMPTY:
		return z;

	case AST_EXPR_ANCHOR:
		if (n->u.anchor.type == AST_ANCHOR_START) {
			return z;
		}

		if (z) {
			n->u.anchor.is_end_nl = 0;
		}

		return !n->u.anchor.is_end_nl;

	case AST_EXPR_CONCAT:
		/*
		 * Note backwards iteration!
		 * z says if every path from the end of the current node n
		 * reaches a \z before consuming input.
		 * The return value says the same for the start of n.
		 * TODO: can bail early here
		 */
		for (i = n->u.concat.count; i > 0; i--) {
			z = rewrite_end_nl(n->u.concat.n[i - 1], z);
		}

		return z;

	case AST_EXPR_ALT: {
		int all = 1;

		/* TODO: can bail early here */
		for (i = 0; i < n->u.alt.count; i++) {
			all &= rewrite_end_nl(n->u.alt.n[i], z);
		}

		return all;
	}

	case AST_EXPR_REPEAT: {
		int e;

		/* another iteration may follow, which can consume input */
		e = rewrite_end_nl(n->u.repeat.e, z && n->u.repeat.max <= 1);
		if (n->u.repeat.min == 0) {
			return z && e;
		}

		return e;
	}

	case AST_EXPR_GROUP:
		return rewrite_end_nl(n->u.group.e, z);

	case AST_EXPR_TOMBSTONE:
		return 1;

	case AST_EXPR_LITERAL:
	case AST_EXPR_CODEPOINT:
	case AST_EXPR_RANGE:
	case AST_EXPR_SUBTRACT:
		return 0;

	default:
		assert(!"unreached");
		abort();
	}
}

int
ast_rewrite(struct ast *ast, enum re_flags flags)
{
	/* TODO: want to merge this int rewrite()'s recursion,
	 * rather than running it as a walk over the entire AST first */
	(void) rewrite_end_nl(ast->expr, 0);

	return rewrite(&ast->pool, ast->expr, flags);
}

