/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>
#include <fsm/pred.h>

#include <adt/set.h>
#include <adt/stateset.h>
#include <adt/edgeset.h>

#include "internal.h"
#include "eager_output.h"

int
fsm_mergestates(struct fsm *fsm, fsm_state_t a, fsm_state_t b,
	fsm_state_t *q)
{
	struct fsm_edge e;
	struct edge_iter it;
	fsm_state_t i, start;

	assert(fsm != NULL);
	assert(a < fsm->statecount);
	assert(b < fsm->statecount);

	/* edges from b */
	if (!state_set_copy(&fsm->states[a].epsilons, fsm->alloc, fsm->states[b].epsilons)) {
		return 0;
	}
	if (!edge_set_copy(&fsm->states[a].edges, fsm->alloc, fsm->states[b].edges)) {
		return 0;
	}

	/* edges to b */
	for (i = 0; i < fsm->statecount; i++) {
		if (state_set_contains(fsm->states[i].epsilons, b)) {
			state_set_remove(&fsm->states[i].epsilons, b);

			if (!fsm_addedge_epsilon(fsm, i, a)) {
				return 0;
			}
		}

		for (edge_set_reset(fsm->states[i].edges, &it); edge_set_next(&it, &e); ) {
			if (e.state != b) {
				continue;
			}

			if (!fsm_addedge_literal(fsm, i, a, e.symbol)) {
				return 0;
			}
		}

		edge_set_remove_state(&fsm->states[i].edges, b);
	}

	if (fsm_getstart(fsm, &start) && start == b) {
		fsm_setstart(fsm, a);
	}

	if (fsm_isend(fsm, b)) {
		fsm_setend(fsm, a, 1);

		if (!fsm_endid_copy(fsm, a, b)) {
			return 0;
		}
	}

	if (!fsm_eager_output_copy(fsm, a, b)) {
		return 0;
	}

	if (!fsm_removestate(fsm, b)) {
		return 0;
	}

	/* fsm_removestate() moved the last state into b's slot.
	 * XXX: we're breaking abstraction here, this is a cheesy fix */
	if (a == fsm->statecount) {
		a = b;
	}

	if (q != NULL) {
		*q = a;
	}

	return 1;
}

