/*
 * Copyright 2019 Shannon F. Stewman
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/transform.h>

#include <re/re.h>
#include <re/strings.h>

#include "ac.h"

struct fsm *
re_strings(const struct fsm_alloc *alloc,
	const char *a[], size_t n,
	enum re_strings_flags flags)
{
	struct re_strings *g;
	struct fsm *fsm;
	size_t i;

	g = re_strings_new();
	if (g == NULL) {
		return NULL;
	}

	for (i = 0; i < n; i++) {
		if (!re_strings_add_str(g, a[i], NULL)) {
			goto error;
		}
	}

	fsm = re_strings_build(g, alloc, flags);
	re_strings_free(g);

	return fsm;

error:

	re_strings_free(g);

	return NULL;
}

struct re_strings *
re_strings_new(void)
{
	return (struct re_strings *) trie_create();
}

void
re_strings_free(struct re_strings *g)
{
	if (g != NULL) {
		trie_free((struct trie_graph *) g);
	}
}

int
re_strings_add_raw(struct re_strings *g, const void *p, size_t n, const fsm_end_id_t *endid)
{
	assert(p != NULL);

	return trie_add_word((struct trie_graph *) g, p, n, endid) != NULL;
}

int
re_strings_add_str(struct re_strings *g, const char *s, const fsm_end_id_t *endid)
{
	assert(s != NULL);

	return re_strings_add_raw(g, s, strlen(s), endid);
}

struct fsm *
re_strings_build(struct re_strings *g,
	const struct fsm_alloc *alloc,
	enum re_strings_flags flags)
{
	struct fsm *fsm;
	fsm_state_t end;
	int have_end, distinct_endid_sinks;

	fsm = NULL;

	if ((flags & RE_STRINGS_ANCHOR_LEFT) == 0) {
		if (trie_add_failure_edges((struct trie_graph *) g) < 0) {
			goto error;
		}
	}

	/* TODO: count trie nodes and fsm_new_statealloc() */
	fsm = fsm_new(alloc);
	if (fsm == NULL) {
		goto error;
	}

	have_end = 0;

	/*
	 * We don't collapse down to a single end state when there are endids
	 * because that would lose information, we need the tree structure to
	 * keep endids distinct. This is very similar to not minimising a DFA
	 * in order to keep endids distinct after unioning a set of patterns.
	 */
	if ((flags & RE_STRINGS_AC_AUTOMATON) == 0 && (flags & RE_STRINGS_ANCHOR_RIGHT) == 0
	&& !trie_has_endids((const struct trie_graph *) g))
	{
		if (!fsm_addstate(fsm, &end)) {
			goto error;
		}

		have_end = 1;
		fsm_setend(fsm, end, 1);

		if (!fsm_addedge_any(fsm, end, end)) {
			goto error;
		}
	} else {
		end = (unsigned) -1; /* appease clang */
	}

	/* TODO: consolidate distinct_endid_sinks into have_end,
	 * we ought to be able to decide this in a single place */
	if ((flags & RE_STRINGS_AC_AUTOMATON) == 0 && (flags & RE_STRINGS_ANCHOR_RIGHT) == 0) {
		distinct_endid_sinks = trie_has_endids((const struct trie_graph *) g);
	} else {
		distinct_endid_sinks = 0;
	}

	if (!trie_to_fsm(fsm, (struct trie_graph *) g, have_end, end, distinct_endid_sinks)) {
		goto error;
	}

	if (distinct_endid_sinks) {
		/*
		 * We're currently producing an NFA here because of the epsilons to
		 * sink states.
		 * I think we were producing one prior to introducing endids anyway,
		 * because of the /./ edges on sink states.
		 *
		 * We could determinise and minimise here, but I prefer to leave that
		 * to the caller; whether it's useful or not depends on what they're
		 * doing with the FSM.
		 * XXX: for the moment I'm doing this here because it's conditional
		 * on distinct_endid_sinks, and that isn't clear to the caller.
		 */
		if (!fsm_determinise(fsm)) {
			goto error;
		}
	}

	return fsm;

error:

	if (fsm != NULL) {
		fsm_free(fsm);
	}

	return NULL;
}

