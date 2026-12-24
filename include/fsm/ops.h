/*
 * Copyright 2008-2026 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#ifndef FSM_OPS_H
#define FSM_OPS_H

/*
 * Regular operators.
 *
 * These change the language of an FSM, so they do not belong in <fsm/transform.h>.
 *
 * Kleene-grammar operators would also live here when we provide them;
 * star, cross, repeat and optional. These are similar to concat.
 *
 * fsm_complement is a set operation instead (because it complements
 * the set of strings in the language), see <fsm/bool.h>.
TODO: these would require a well-formed FSM
TODO: i don't like that this just has two functions in it
TODO: think of a better name than ops.h
 */

struct fsm;
struct fsm_combine_info;

/*
 * Concatenate b after a. This is not commutative.
 */
struct fsm *
fsm_concat(struct fsm *a, struct fsm *b,
	struct fsm_combine_info *combine_info);

/*
 * Reverse the given fsm. This may result in an NFA.
 *
 * Returns 1 on success, or 0 on error.
 */
int
fsm_reverse(struct fsm *fsm);

#endif

