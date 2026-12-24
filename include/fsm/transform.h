/*
 * Copyright 2008-2026 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#ifndef FSM_TRANSFORM_H
#define FSM_TRANSFORM_H

/*
 * Structural transformations.
 *
 * These are not about constructing an FSM; these are transformations
 * on an FSM. So they expect a "well-formed" FSM to be passed.
 * The language of the FSM isn't altered; these functions operate
 * on the structure of the graph.
 *
 * Because the language isn't altered, only one FSM can be passed.
 * So as a byproduct of not altering the language, these are all
 * unary operators.
TODO: explain these einval about things
TODO: are they all on the language of an FSM?
TODO: also einval for bool.h
TODO: these would require a well-formed FSM
 */

struct fsm;

/*
 * Make a DFA complete, as per fsm_iscomplete.
TODO: explain this doesn't change the language the FSM accepts
 */
int
fsm_complete(struct fsm *fsm,
	int (*predicate)(const struct fsm *, fsm_state_t));

/*
 * Convert an fsm to a DFA.
 * This is equivalent to fsm_determinise_with_limit(fsm, 0);
 *
 * Returns false on error; see errno.
 */
int
fsm_determinise(struct fsm *fsm);

/*
 * Determinise with a configuration for state limit.
 * The state limit is the maximum count of DFA states constructed for output.
 * The count of NFA states is not limited.
 *
 * Passing state_limit of 0 means no limit.
TODO: move state_limit to errno
 */
enum fsm_determinise_res {
	FSM_DETERMINISE_OK,
	FSM_DETERMINISE_STATE_LIMIT_REACHED,
	FSM_DETERMINISE_ERRNO,
};
enum fsm_determinise_res
fsm_determinise_with_limit(struct fsm *fsm, size_t state_limit);

/*
 * Minimize a DFA to its canonical form.
 *
 * Returns false on error; see errno.
 */
int
fsm_minimise(struct fsm *fsm);

/*
 * Convert an NFA with epsilon transitions to an NFA without
 * epsilon transitions.
 *
 * Returns false on error; see errno.
 */
int
fsm_remove_epsilons(struct fsm *fsm);

/*
 * Trim away "dead" states. More formally, this recursively removes
 * unreachable states (i.e. those in a subgraph which is disjoint from
 * the state state's connected component), and optionally non-end
 * states that do not have a path to an end state.
 *
 * If mode == FSM_TRIM_START_AND_END_REACHABLE and shortest_end_depth is
 * non-NULL, then allocate and write an array with the length of the
 * shortest distance to an end state for each state (post-trim) into
 * *shortest_end_distance. Since checking for paths to an end state
 * already does most of the work, this can be calculated at the same
 * time with little overhead, and some operations (such as minimising)
 * can make use of that information. On error, this array will
 * automatically be freed.
 *
 * Returns how many states were removed, or -1 on error.
 */
enum fsm_trim_mode {
	/* Remove states unreachable from the start state. */
	FSM_TRIM_START_REACHABLE,
	/* Also remove states without a path to an end state. */
	FSM_TRIM_START_AND_END_REACHABLE
};
long
fsm_trim(struct fsm *fsm, enum fsm_trim_mode mode,
	unsigned **shortest_end_distance);

#endif

