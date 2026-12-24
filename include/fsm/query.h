/*
 * Copyright 2008-2026 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#ifndef FSM_QUERY_H
#define FSM_QUERY_H

/*
 * Queries on FSM.
TODO: are they all on the language of an FSM?
TODO: explain here we're querying the entire FSM, shortest path violates this
TODO: these would require a well-formed FSM
*/

struct fsm;
struct path; /* XXX */

/*
 * Return 1 if the fsm does not match anything;
 * 0 if anything matches (including the empty string),
 * or -1 on error.
 */
int
fsm_empty(const struct fsm *fsm);

/*
 * Return 1 if two fsm are equal, 0 if they're not,
 * or -1 on error.
 *
 * FSM are considered equal if they are language-equivalent
 * (see fsm_equivalent), and also that each string in the language
 * keys to matching sets of endids.
 */
int
fsm_equal(const struct fsm *a, const struct fsm *b);

/*
 * Return 1 if two fsm are language-equivalent.
 *
 * Formally this means the set of strings in L(a) matches
 * the set of strings in L(b). This ignores endids.
 *
 * This is not an isomorphism; FSM with language-equivalence may have
 * different physical structures for their states and edges.
 */
int
fsm_equivalent(const struct fsm *a, const struct fsm *b);

/*
 * Produce a short legible string that matches up to a goal state.
 *
 * The given FSM is expected to be an epsilon-free NFA.
 */
int
fsm_example(const struct fsm *fsm, fsm_state_t goal,
	char *buf, size_t bufsz);

/*
 * Find the least-cost ("shortest") path between two states.
 *
 * A discovered path is returned, or NULL on error. If the goal is not
 * reachable, then the path returned will be non-NULL but will not contain
 * the goal state.
 *
 * The given FSM is expected to be an epsilon-free NFA.
 */
struct path *
fsm_shortest(const struct fsm *fsm,
	fsm_state_t start, fsm_state_t goal,
	unsigned (*cost)(fsm_state_t from, fsm_state_t to, char c));

#endif

