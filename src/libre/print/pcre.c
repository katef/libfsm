/*
 * Copyright 2018 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <limits.h>
#include <ctype.h>

#include <print/esc.h>

#include <adt/bitmap.h>

#include <re/re.h>

#include "../ast.h"
#include "../print.h"

static void
pp_iter(FILE *f, const struct fsm_options *opt, enum re_flags *re_flags,
	const struct ast_expr *n);

static int
prec(const struct ast_expr *n)
{
	switch (n->type) {
	case AST_EXPR_LITERAL:
	case AST_EXPR_CODEPOINT:
	case AST_EXPR_RANGE:
	case AST_EXPR_GROUP:
	case AST_EXPR_TOMBSTONE:
		return 0;

	case AST_EXPR_REPEAT:
		return 1;

	case AST_EXPR_ANCHOR:
	case AST_EXPR_EMPTY:
		/* anchor and empty are special: although they take no
		 * operands, it is not possible to get these as the
		 * operand of a repeat expression without parentheses:
		 * "*" or "^*" are syntax errors, but "(?:)*" and
		 * "(?:^)*" are valid */
		return 2;

	case AST_EXPR_CONCAT:
	case AST_EXPR_SUBTRACT:
		return 3;

	case AST_EXPR_ALT:
		return 4;

	default:
		assert(!"unreached");
		abort();
	}
}

static void
re_flags_print(FILE *f, enum re_flags fl)
{
	if (fl & RE_ICASE  ) { fprintf(f, "i"); }
	if (fl & RE_TEXT   ) { fprintf(f, "g"); }
	if (fl & RE_MULTI  ) { fprintf(f, "m"); }
	if (fl & RE_REVERSE) { fprintf(f, "r"); }
	if (fl & RE_SINGLE ) { fprintf(f, "s"); }
	if (fl & RE_ZONE   ) { fprintf(f, "z"); }
}

enum {
	RE_FLAGS_PRINTABLE = RE_ICASE | RE_TEXT | RE_MULTI | RE_REVERSE | RE_SINGLE | RE_ZONE
};

static void
print_flags(FILE *f, enum re_flags re_flags, enum re_flags fl)
{
	if (((fl ^ re_flags) & RE_FLAGS_PRINTABLE) == 0U) {
		return;
	}

	fprintf(f, "(?");
	re_flags_print(f, fl & ~re_flags);
	if (re_flags & ~fl & RE_FLAGS_PRINTABLE) {
		fprintf(f, "-");
		re_flags_print(f, re_flags & ~fl);
	}
	fprintf(f, ")");
}

static void
print_endpoint(FILE *f, const struct fsm_options *opt, const struct ast_endpoint *e)
{
	switch (e->type) {
	case AST_ENDPOINT_LITERAL:
		pcre_escputc(f, opt, (char) e->u.literal.c);
		break;

	case AST_ENDPOINT_CODEPOINT:
		fprintf(f, "\\x{%" PRIX32 "}", e->u.codepoint.u);
		break;

	default:
		assert(!"unreached");
		break;
	}
}

static int
print_charset(FILE *f, const struct fsm_options *opt, enum re_flags fl,
	const struct bm *bm)
{
	struct bm tmp;

	assert(f != NULL);
	assert(opt != NULL);
	assert(bm != NULL);

	if ((fl & RE_ICASE)) {
		char s[1 + 1 + (UCHAR_MAX + 1) * (sizeof "\\x00" - 1) + 1 + 1]; /* "[^...]" worst case */
		unsigned c;

		/*
		 * For a complemented form, [^...] folding case must also be inverted.
		 *
		 * bm_print() decides whether to emit [^...] or [...] based on the
		 * number of elements, it does whatever seems most compact.
		 * So whether to set or unset depends on an internal decision in
		 * bm_print().
		 *
		 * My solution here is to bm_snprint() and look at what happens.
		 * This is hella expensive (it prints to a memstream fd, but I prefer
		 * it over reproducing internal logic here and drifting later.
		 */
		if (-1 == bm_snprint(bm, opt, s, sizeof s, 1, pcre_escputc_class)) {
			return -1;
		}

		bm_copy(&tmp, bm);

		for (c = 0; c <= UCHAR_MAX; c++) {
			if (isupper(c)) {
				(s[1] == '^' ? bm_set : bm_unset)(&tmp, c);
			}
		}

		bm = &tmp;
	}

	/*
	 * Avoid printing [x] for a single character. This is after case folding,
	 * so (?i)[aA] prints as just `a`. Note pcre_escputc here, because this
	 * isn't inside boxed output.
	 */
	if (bm_count(bm) == 1) {
		return bm_print(f, opt, bm, 0, pcre_escputc);
	}

	return bm_print(f, opt, bm, 1, pcre_escputc_class);
}

static void
pp_atomic(FILE *f, const struct fsm_options *opt, enum re_flags *re_flags,
	struct ast_expr *n, const struct ast_expr *parent)
{
	assert(f != NULL);
	assert(opt != NULL);

	if (prec(n) < prec(parent)) {
		pp_iter(f, opt, re_flags, n);
	} else if (prec(n) == prec(parent) && n->type != AST_EXPR_REPEAT) {
		/* a{1}{2} would be a syntax error, we need (?:a{1}){2} */
		pp_iter(f, opt, re_flags, n);
	} else {
		enum re_flags local_flags = *re_flags;
		fprintf(f, "(?:");
		pp_iter(f, opt, &local_flags, n);
		fprintf(f, ")");
	}
}

static void
pp_iter(FILE *f, const struct fsm_options *opt, enum re_flags *re_flags,
	const struct ast_expr *n)
{
	assert(f != NULL);
	assert(opt != NULL);

	if (n == NULL) {
		return;
	}

	print_flags(f, *re_flags, n->re_flags);
	*re_flags = n->re_flags;

	switch (n->type) {
	case AST_EXPR_EMPTY:
		break;

	case AST_EXPR_CONCAT: {
		size_t i;

		for (i = 0; i < n->u.concat.count; i++) {
			pp_atomic(f, opt, re_flags, n->u.concat.n[i], n);
		}

		break;
	}

	case AST_EXPR_ALT: {
		struct bm bm;
		size_t i;
		int sep;

		sep = 0;

		/*
		 * The general idea here is to run through all alts and pick up
		 * single characters for a bitmap, printing non-bitmappable children
		 * as we go. Then after iteration, print the bitmap in [xyz] form.
		 */
		/* TODO: not in utf8 mode, [^xyz] would be incorrect */
		bm_clear(&bm);

		for (i = 0; i < n->u.alt.count; i++) {
			struct bm tmp;

			/*
			 * This is not the same as nullability of the alt node itself.
			 * see ast_expr_charset() for explanation of the same situation.
			 *
			 * We're reproducing the same idea here because here we're
			 * going to some effort to merge each child into one set where
			 * possible, and handling the others separately. So we don't just
			 * decline the bitmap construction for the entire alt node.
			 */
			if (ast_expr_is_nullable(n->u.alt.n[i])) {
				if (sep) {
					fprintf(f, "|");
				}

				pp_atomic(f, opt, re_flags, n->u.alt.n[i], n);
				sep = 1;
				continue;
			}

			/* ast_expr_charset() may add members before failing */
			bm_clear(&tmp);

			if (!ast_expr_charset(n->u.alt.n[i], n->re_flags, &tmp)) {
				if (sep) {
					fprintf(f, "|");
				}

				pp_atomic(f, opt, re_flags, n->u.alt.n[i], n);
				sep = 1;
				continue;
			}

			bm_union(&bm, &tmp);
		}

		if (bm_any(&bm)) {
			if (sep) {
				fprintf(f, "|");
			}

			/* the bitmap was collected under the alt's flags,
			 * which the children printed above may have changed */
			print_flags(f, *re_flags, n->re_flags);
			*re_flags = n->re_flags;

			(void) print_charset(f, opt, n->re_flags, &bm);
		}

		break;
	}

	case AST_EXPR_LITERAL:
		pcre_escputc(f, opt, n->u.literal.c);
		break;

	case AST_EXPR_CODEPOINT:
		fprintf(f, "\\x{%" PRIX32 "}", n->u.codepoint.u);
		break;

	case AST_EXPR_REPEAT: {
		size_t i;

		static const struct {
			unsigned m;
			unsigned n;
			const char *op;
		} a[] = {
#define _ AST_COUNT_UNBOUNDED
			{ 0, 0, "{0}" },
			{ 0, _, "*"   },
			{ 0, 1, "?"   },
			{ 1, _, "+"   },
			{ 1, 1, ""    }
#undef _
		};

		pp_atomic(f, opt, re_flags, n->u.repeat.e, n);

		assert(n->u.repeat.max == AST_COUNT_UNBOUNDED || n->u.repeat.max >= n->u.repeat.min);

		/*
		 * n{1,1} is possible here e.g. for (?:^)+ because the n{1,} is only
		 * rewritten into n{1,1} during the ast analysis pass, and ast_rewrite
		 * runs before that. so ast_rewrite never sees the n{1,1}.
		 */

		for (i = 0; i < sizeof a / sizeof *a; i++) {
			if (a[i].m == n->u.repeat.min && a[i].n == n->u.repeat.max) {
				fprintf(f, "%s", a[i].op);
				break;
			}
		}

		if (i == sizeof a / sizeof *a) {
			fprintf(f, "{");
			fprintf(f, "%u", n->u.repeat.min);
			if (n->u.repeat.max == n->u.repeat.min) {
				/* nothing */
			} else if (n->u.repeat.max == AST_COUNT_UNBOUNDED) {
				fprintf(f, ",");
			} else {
				fprintf(f, ",");
				fprintf(f, "%u", n->u.repeat.max);
			}
			fprintf(f, "}");
		}

		break;
	}

	case AST_EXPR_GROUP: {
		enum re_flags local_flags = *re_flags;
		fprintf(f, "(");
		pp_iter(f, opt, &local_flags, n->u.group.e);
		fprintf(f, ")");
		break;
	}

	case AST_EXPR_ANCHOR:
		assert(n->u.anchor.type == AST_ANCHOR_START || n->u.anchor.type == AST_ANCHOR_END);
		if (n->u.anchor.type == AST_ANCHOR_START) {
			fprintf(f, "^");
		} else if (n->u.anchor.is_end_nl) {
			fprintf(f, "$");
		} else {
			fprintf(f, "\\z");
		}
		break;

	case AST_EXPR_SUBTRACT: {
		{
			struct bm bm;

			bm_clear(&bm);
			if (ast_expr_charset(n, *re_flags, &bm)) {
				(void) print_charset(f, opt, n->re_flags, &bm);
				break;
			}
		}

		/* this is a best effort; the idea here is that lookaround is close enough.
		 * is it exactly equivalent to subtraction? i don't know */
		enum re_flags local_flags = *re_flags;
		fprintf(f, "(?!");
		pp_iter(f, opt, &local_flags, n->u.subtract.b);
		fprintf(f, ")");
		pp_atomic(f, opt, re_flags, n->u.subtract.a, n);
		break;
	}

	case AST_EXPR_RANGE:
		if ((n->re_flags & RE_SINGLE) &&
			n->u.range.from.u.literal.c == 0x00 &&
			n->u.range.to.u.literal.c == 0xff)
		{
			fprintf(f, ".");
			break;
		}

		fprintf(f, "[");
		print_endpoint(f, opt, &n->u.range.from);
		fprintf(f, "-");
		print_endpoint(f, opt, &n->u.range.to);
		fprintf(f, "]");
		break;

	case AST_EXPR_TOMBSTONE:
		fprintf(f, "[^\\x00-\\xff]");
		break;

	default:
		assert(!"unreached");
	}
}

void
ast_print_pcre(FILE *f, const struct fsm_options *opt,
	enum re_flags re_flags, const struct ast *ast)
{
	const struct ast_expr *e;

	assert(f != NULL);
	assert(opt != NULL);
	assert(ast != NULL);

	/* skip the implicit () around the whole expression for group 0 */
	/* TODO: need to confirm this is correct wrt local flags */
	if (ast->expr->type == AST_EXPR_GROUP && ast->expr->u.group.id == 0) {
		e = ast->expr->u.group.e;
	} else {
		e = ast->expr;
	}

	pp_iter(f, opt, &re_flags, e);

	fprintf(f, "\n");
}

