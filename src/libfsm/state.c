/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>

#include <adt/alloc.h>
#include <adt/set.h>
#include <adt/stateset.h>
#include <adt/edgeset.h>

#include "internal.h"
#include "endids.h"
#include "eager_output.h"

int
fsm_addstate(struct fsm *fsm, fsm_state_t *state)
{
	assert(fsm != NULL);

	if (!fsm_addstate_bulk(fsm, 1)) {
		return 0;
	}

	if (state != NULL) {
		*state = fsm->statecount - 1;
	}

	return 1;
}

int
fsm_addstate_bulk(struct fsm *fsm, size_t n)
{
	const size_t max_state = FSM_STATECOUNT_MAX;

	assert(fsm != NULL);
	assert(fsm->statecount <= max_state);
	assert(max_state <= SIZE_MAX / 2);
	assert(2 * (max_state - 1) <= SIZE_MAX / sizeof *fsm->states);

	if (n > max_state - fsm->statecount) {
		errno = ENOMEM;
		return 0;
	}

	assert(fsm->statecount + n <= max_state);

	if (fsm->statecount + n > fsm->statealloc) {
		struct fsm_state *tmp;
		size_t count;

		assert(fsm->statealloc > 0);
		count = fsm->statealloc;
		do {
			assert(count < fsm->statecount + n);
			assert(count <= max_state - 1);
			assert(count <= SIZE_MAX / 2); /* because max_state * 2 < SIZE_MAX */

			count *= 2;
		} while (count < fsm->statecount + n);

		assert(count <= 2 * (max_state - 1));
		assert(count <= SIZE_MAX / sizeof *fsm->states);

		/* TODO: something better than one contigious realloc */
		tmp = f_realloc(fsm->alloc, fsm->states, count * sizeof *fsm->states);
		if (tmp == NULL) {
			return 0;
		}

		fsm->statealloc = count;
		fsm->states = tmp;
	}

	/* not portable */
	memset(fsm->states + fsm->statecount, '\0', n * sizeof *fsm->states);

	fsm->statecount += n;

	return 1;
}

int
fsm_removestate(struct fsm *fsm, fsm_state_t state)
{
	fsm_state_t start, i;

	assert(fsm != NULL);
	assert(state < fsm->statecount);

	/*
	 * endids are stored outwith a state, but keyed by fsm_state_t.
	 * here we're reampping the numbering for states to account for the
	 * forthcoming removal.
	 *
	 * sadly we can't if (fsm_isend(fsm, state)) for this entire block,
	 * beause aho-corasick-style "eager" outputs apply to non-end states too.
	 * XXX: allocating for this is crazy expensive, there has to be a better way
	 */
	{
		fsm_state_t *mapping;

		mapping = f_malloc(fsm->alloc, fsm->statecount * sizeof *mapping);
		if (mapping == NULL) {
			return 0;
		}

		for (i = 0; i < fsm->statecount; i++) {
			mapping[i] = i != state ? i : FSM_STATE_REMAP_NO_STATE;
		}
		if (state != fsm->statecount - 1) {
			mapping[fsm->statecount - 1] = state;
		}

		if (!fsm_endid_compact(fsm, mapping, fsm->statecount)) {
			f_free(fsm->alloc, mapping);
			return 0;
		}

		if (!fsm_eager_output_compact(fsm, mapping, fsm->statecount)) {
			f_free(fsm->alloc, mapping);
			return 0;
		}

		f_free(fsm->alloc, mapping);
	}

	/* TODO: we also need to do this for captures */

	/* for endcount accounting */
	fsm_setend(fsm, state, 0);

	for (i = 0; i < fsm->statecount; i++) {
		state_set_remove(&fsm->states[i].epsilons, state);
		if (fsm->states[i].edges != NULL) {
			edge_set_remove_state(&fsm->states[i].edges, state);
		}
	}

	state_set_free(fsm->states[state].epsilons);
	edge_set_free(fsm->alloc, fsm->states[state].edges);

	if (fsm_getstart(fsm, &start) && start == state) {
		fsm_clearstart(fsm);
	}

	assert(fsm->statecount >= 1);

	/*
	 * In order to avoid a hole, we move the last state over the removed index.
	 * This need a pass over all transitions to renumber any which point to
	 * that (now rehoused) state.
	 * TODO: this is terribly expensive. I would rather a mechanism for keeping
	 * a hole, perhaps done by ranges over a globally-shared state array.
	 */
	if (state < fsm->statecount - 1) {
		fsm->states[state] = fsm->states[fsm->statecount - 1];

		if (fsm_getstart(fsm, &start) && start == fsm->statecount - 1) {
			fsm_setstart(fsm, state);
		}

		for (i = 0; i < fsm->statecount - 1; i++) {
			state_set_replace(&fsm->states[i].epsilons, fsm->statecount - 1, state);
			if (!edge_set_replace_state(&fsm->states[i].edges, fsm->alloc, fsm->statecount - 1, state)) {
				return 0;
			}
		}
	}

	fsm->statecount--;
	return 1;
}

static fsm_state_t
mapping_cb(fsm_state_t id, const void *opaque)
{
	const fsm_state_t *mapping = opaque;
	return mapping[id];
}

#define LOG_COMPACT 0

int
fsm_compact_states(struct fsm *fsm,
    fsm_state_filter_fun *filter, void *opaque,
    size_t *removed)
{
	fsm_state_t i, old_start = FSM_STATE_REMAP_NO_STATE;
	fsm_state_t dst;
	size_t kept, removed_count;
	const fsm_state_t orig_statecount = fsm->statecount;

	fsm_state_t *mapping = f_malloc(fsm->alloc,
	    orig_statecount * sizeof(mapping[0]));
	if (mapping == NULL) {
		return 0;
	}

	/* Build compacted mapping. */
	for (i = 0, kept = 0; i < orig_statecount; i++) {
		if (filter(i, opaque)) {
			mapping[i] = kept;
			kept++;
		} else {
			mapping[i] = FSM_STATE_REMAP_NO_STATE;
			/* for endpoint accounting */
			fsm_setend(fsm, i, 0);
		}
#if LOG_COMPACT > 0
		fprintf(stderr, "fsm_compact_states: mapping[%u] == %d, kept %zu\n", i, mapping[i], kept);
#endif
	}

	/* Clear start state, if doomed. */
	if (fsm_getstart(fsm, &old_start)) {
		if (mapping[old_start] == FSM_STATE_REMAP_NO_STATE) {
			fsm_clearstart(fsm);
			old_start = FSM_STATE_REMAP_NO_STATE;
#if LOG_COMPACT > 0
			fprintf(stderr, "fsm_compact_states: clearing old start state %d\n", old_start);
#endif
		}
	}

	/* Update edges to new, compacted IDs on all live states. */
	for (i = 0; i < orig_statecount; i++) {
		struct fsm_state *s = &fsm->states[i];
		if (mapping[i] == FSM_STATE_REMAP_NO_STATE) {
#if LOG_COMPACT > 0
			fprintf(stderr, "fsm_compact_states: skipping doomed state %d\n", i);
#endif
			continue; /* skip -- doomed */
		}
#if LOG_COMPACT > 0
		fprintf(stderr, "fsm_compact_states: compacting epsilons on state %d\n", i);
#endif
		state_set_compact(&s->epsilons, mapping_cb, mapping);
		if (fsm->states[i].edges != NULL) {
			if (!edge_set_compact(&s->edges, fsm->alloc, mapping_cb, mapping)) {
				f_free(fsm->alloc, mapping);
				return 0;
			}
		}
	}

	/* Compact live states, discarding dead states. */
	for (i = 0, dst = 0, removed_count = 0; i < orig_statecount; i++) {
		assert(dst <= i);
		if (mapping[i] == FSM_STATE_REMAP_NO_STATE) { /* dead */
			state_set_free(fsm->states[i].epsilons);
			edge_set_free(fsm->alloc, fsm->states[i].edges);

			fsm->statecount--;
			removed_count++;
#if LOG_COMPACT > 0
			fprintf(stderr, "fsm_compact_states: removing dead state %d, statecount now %zu, removed %zu\n",
			    i, fsm->statecount, removed_count);
#endif
		} else {				      /* keep */
			if (dst != i) {
				memcpy(&fsm->states[dst],
				    &fsm->states[i],
				    sizeof(fsm->states[0]));
			}
#if LOG_COMPACT > 0
			fprintf(stderr, "fsm_compact_states: keeping state %d as %d\n", i, dst);
#endif
			dst++;
		}
	}

	/* Remap end metadata */
	if (!fsm_endid_compact(fsm, mapping, orig_statecount)) {
		f_free(fsm->alloc, mapping);
		return 0;
	}
	if (!fsm_eager_output_compact(fsm, mapping, orig_statecount)) {
		f_free(fsm->alloc, mapping);
		return 0;
	}

	if (fsm->linkage_info != NULL) {
		struct linkage_info *li = fsm->linkage_info;

		if (li->unanchored_start_loop != LINKAGE_NO_STATE) {
			li->unanchored_start_loop = mapping[li->unanchored_start_loop];
		}
		if (li->unanchored_end_loop != LINKAGE_NO_STATE) {
			li->unanchored_end_loop = mapping[li->unanchored_end_loop];
		}
		if (li->unanchored_end_loop_end != LINKAGE_NO_STATE) {
			li->unanchored_end_loop_end = mapping[li->unanchored_end_loop_end];
		}

		state_set_compact(&li->anchored_starts, mapping_cb, mapping);
		state_set_compact(&li->anchored_ends, mapping_cb, mapping);
	}

	assert(dst == kept);
	assert(kept == fsm->statecount);

	/* Update start state */
	if (fsm->statecount == 0) {
		fsm_clearstart(fsm);
	} else if (old_start != FSM_STATE_REMAP_NO_STATE) {
		const fsm_state_t new_start = mapping[old_start];
		assert(new_start < fsm->statecount);
		fsm_setstart(fsm, new_start);
#if LOG_COMPACT > 0
			fprintf(stderr, "fsm_compact_states: setting new start state %d\n", new_start);
#endif
	}

	if (fsm->statecount < orig_statecount/2) {
		/* todo: resize backing array, if significantly smaller? */
	}

	f_free(fsm->alloc, mapping);

	if (removed != NULL) {
		*removed = removed_count;
	}
	return 1;
}
