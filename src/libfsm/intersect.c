/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include <fsm/fsm.h>
#include <fsm/bool.h>
#include <fsm/pred.h>
#include <fsm/transform.h>
#include <fsm/walk.h>

#include "walk2.h"

struct fsm *
fsm_intersect(struct fsm *a, struct fsm *b)
{
	struct fsm *q;

	assert(a != NULL);
	assert(b != NULL);

	if (!fsm_all(a, fsm_isdfa)) {
		if (!fsm_determinise(a)) {
			goto error;
		}
	}

	if (!fsm_all(b, fsm_isdfa)) {
		if (!fsm_determinise(b)) {
			goto error;
		}
	}

	/*
	 * This is intersection implemented by walking sets of states through
	 * both FSM simultaneously, as described by Hopcroft, Motwani and Ullman
	 * (2001, 2nd ed.) 4.2, Closure under Intersection.
	 *
	 * This could also be done in terms of complements and union,
	 * by DeMorgan's theorem:
	 *
	 *     a ∩ b = ~(~a ∪ ~b)
	 */

	/*
	 * The intersection of two FSM consists of only those items which
	 * are present in _BOTH.
	 */
	q = fsm_walk2(a, b, FSM_WALK2_BOTH, FSM_WALK2_BOTH);
	if (q == NULL) {
		goto error;
	}

	fsm_free(a);
	fsm_free(b);

	return q;

error:

	fsm_free(a);
	fsm_free(b);

	return NULL;
}

