/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#include <errno.h>

#include <fsm/fsm.h>
#include <fsm/bool.h>
#include <fsm/ops.h>
#include <fsm/pred.h>
#include <fsm/walk.h>

#include "internal.h"

struct fsm *
fsm_concat(struct fsm *a, struct fsm *b,
	struct fsm_combine_info *combine_info)
{
	struct fsm_combine_info combine_info_internal;
	struct fsm *q;
	fsm_state_t ea, sb;
	fsm_state_t sq;
	fsm_state_t i;

	if (combine_info == NULL) {
		combine_info = &combine_info_internal;
	}

	assert(a != NULL);
	assert(b != NULL);

	if (a->alloc != b->alloc) {
		goto einval;
	}

	if (a->statecount == 0) { fsm_free(a); return b; }
	if (b->statecount == 0) { fsm_free(b); return a; }

	if (!fsm_has(a, fsm_isend)) {
		goto einval;
	}

	if (!fsm_getstart(a, &sq) || !fsm_getstart(b, &sb)) {
		goto einval;
	}

	if (!fsm_collate(a, &ea, fsm_isend)) {
		fsm_free(a);
		fsm_free(b);
		return NULL;
	}

	for (i = 0; i < a->statecount; i++) {
		fsm_setend(a, i, 0);
	}

	q = fsm_merge(a, b, combine_info);
	if (q == NULL) {
		return NULL;
	}

	sq += combine_info->base_a;
	ea += combine_info->base_a;
	sb += combine_info->base_b;

	/*
	 * The textbook approach is to create epsilon transition(s) from the end
	 * state of one FSM to the start state of the next FSM.
	 *
	 *     a: ⟶ ○ ··· ◎
	 *                       a b: ⟶ ○ ··· ○ ⟶ ○ ··· ◎
	 *     b: ⟶ ○ ··· ◎                a         b   
	 *
	 * In this implementation, if multiple end states are present, they are
	 * first collated together by epsilon transitions to a single end state.
	 * Then that single state is linked to the next FSM.
	 */

	if (!fsm_addedge_epsilon(q, ea, sb)) {
		goto error;
	}

	fsm_setstart(q, sq);

	return q;

error:

	fsm_free(q);

	return NULL;

einval:

	fsm_free(a);
	fsm_free(b);

	errno = EINVAL;
	return NULL;
}

