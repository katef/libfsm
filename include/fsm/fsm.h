/*
 * Copyright 2008-2017 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#ifndef FSM_H
#define FSM_H

/*
 * This header is mostly concerned with the mechanics of constricting FSM,
 * rather than with automata theory kind of things. These are "low level"
 * graph datastructure functions, rather than being about the language
 * that the graph represents.
 *
 * During construction an FSM in libfsm need not be "well formed", that is
 * it may not meet the formal definition of an FSM. In particular, setting
 * a start state is done explicitly, and since states are created explicitly,
 * it is possible to have an FSM with no states. The functions here are
 * generally fine with this, unlike language-orientated operations elsewhere.
TODO: confirm well-formedness expectations case-by-case
TODO: explain what other headers exist, see also...
 */

struct fsm;
struct fsm_alloc;
struct fsm_combine_info;

/*
 * States in libfsm are referred to by a 0-based numeric index.
 *
 * This is an unsigned integer type. Exactly which type is
 * supposed to be private, and may be changed.
 */
typedef unsigned int fsm_state_t;

/*
 * When combining two FSMs, it can sometimes be useful to know the
 * offsets to their original start states and captures.
 * If passed in, this struct will be updated with those details.
 */
struct fsm_combine_info {
	fsm_state_t base_a;
	fsm_state_t base_b;
	unsigned capture_base_a;
	unsigned capture_base_b;
};

struct fsm_combined_base_pair {
	fsm_state_t state;
	unsigned capture;
};

/*
 * Create a new FSM.
 *
 * This is to be freed with fsm_free(). A structure allocated from fsm_new()
 * is expected to be passed as the "fsm" argument to the functions in this API.
 *
 * An fsm_alloc pointer may be passed for callbacks on memory allocation.
 * This may be NULL, in which case the default libc functions are used.
 * When non-NULL, the storage pointed to must remain extant until fsm_free().
 *
 * Returns NULL on error; see errno.
 * TODO: perhaps automatically create a start state, and never have an empty FSM
 */
struct fsm *
fsm_new(const struct fsm_alloc *alloc);

/*
 * As fsm_new(), but with an explicit number of pre-allocated states.
 *
 * This is intended to save on internal reallocations for situations
 * where it's known in advance exactly how many states an FSM will have.
 * You can still add more states per usual.
 */
struct fsm *
fsm_new_statealloc(const struct fsm_alloc *alloc, size_t statealloc);

/*
 * Free a structure created by fsm_new(), and all of its contents.
 * No other pointers returned by this API are to be freed individually.
 */
void
fsm_free(struct fsm *fsm);

/*
 * Duplicate an FSM.
 */
struct fsm *
fsm_clone(const struct fsm *fsm);

/*
 * Copy the contents of src over dst, and free src.
 */
void
fsm_move(struct fsm *dst, struct fsm *src);

/*
 * Merge states from a and b.
 *
 * This is a memory-management operation only; the storage for the two sets
 * of states is combined, but no edges are added. a and b can appear in the
 * merged FSM in either order.
 *
 * The resulting FSM has two disjoint sets, and no start state.
 *
 * If non-NULL, the combine_info struct will be updated to note the new
 * base offsets for the pair of FSMs.
 */
struct fsm *
fsm_merge(struct fsm *a, struct fsm *b,
	struct fsm_combine_info *combine_info);

/*
 * Add a state.
 *
 * Returns 1 on success, or 0 on error; see errno.
 */
int
fsm_addstate(struct fsm *fsm, fsm_state_t *state);

/*
 * Add multiple states.
 */
int
fsm_addstate_bulk(struct fsm *fsm, size_t n);

/*
 * Remove a state. Any edges transitioning to this state are also removed.
 */
int
fsm_removestate(struct fsm *fsm, fsm_state_t state);

/*
 * Use the state passed in via opaque to determine whether the state[id]
 * will have a new ID <= the current ID or be removed (in which case,
 * the callback should return FSM_STATE_REMAP_NO_STATE).
 *
 * Whether this can be used to combine states or just compact them
 * depends on the caller.
XXX: internal to ADTs
 */
#define FSM_STATE_REMAP_NO_STATE ((fsm_state_t)-1)
typedef fsm_state_t
fsm_state_remap_fun(fsm_state_t id, const void *opaque);

/*
 * Use the state passed in via opaque to determine whether
 * to keep state[id].
 */
typedef int
fsm_state_filter_fun(fsm_state_t id, void *opaque);

/*
 * Rewrite the FSM by eliminating states that should be
 * removed (according to the remap callback) and then
 * compacting the rest.
 *
 * This cannot be used to combine multiple states.
 */
int
fsm_compact_states(struct fsm *fsm,
	fsm_state_filter_fun *filter, void *opaque,
	size_t *removed);

/*
 * Add an edge from a given state to a given state, labelled with the given
 * label. If an edge to that state of the same label already exists, the
 * existing edge is used instead, and a new edge is not added.
 *
 * Edges may be one of the following types:
 *
 * - An epsilon transition.
 * - Any character
 * - A literal character. The character '\0' is permitted.
 * - A range of literal characters (inclusive), where x <= y.
 *
 * fsm_addedge_any() is equivalent to fsm_addedge_range() of 0..UCHAR_MAX,
 * and fsm_addedge_range() is equivalent to calling fsm_addedge_literal()
 * for each symbol in turn.
 *
 * Returns 1 on success, or 0 on error; see errno.
 */

int
fsm_addedge_epsilon(struct fsm *fsm, fsm_state_t from, fsm_state_t to);

int
fsm_addedge_any(struct fsm *fsm, fsm_state_t from, fsm_state_t to);

int
fsm_addedge_literal(struct fsm *fsm, fsm_state_t from, fsm_state_t to,
	char c);

int
fsm_addedge_range(struct fsm *fsm, fsm_state_t from, fsm_state_t to,
	char x, char y);

/*
 * Find the mode (as in median, mode and average) of the set of states to which
 * all edges from a given state transition. This is not stable (as in sort order
 * stability); if two desination states have equal frequency, then one is chosen
 * arbitrarily to be considered the mode.
 *
 * If non-NULL, the mode's frequency is written out to the freq pointer.
 *
 * A target state is only considered as a mode if it has more than one occurance.
 * Returns NULL if there is no mode (e.g. the given state has no edges),
 * and *freq is unchanged.
 */
fsm_state_t
fsm_findmode(const struct fsm *fsm, fsm_state_t state, unsigned int *freq);

/*
 * Mark a given state as being an end state or not. The value of end is treated
 * as a boolean; if zero, the state is not an end state. If non-zero, the state
 * is marked as an end state.
 */
void
fsm_setend(struct fsm *fsm, fsm_state_t state, int end);

/*
 * Find the state (if there is just one), or add epsilon edges from all states,
 * for which the given predicate is true.
 *
 * Returns 1 on success, or 0 on error; see errno.
 */
int
fsm_collate(struct fsm *fsm, fsm_state_t *state,
	int (*predicate)(const struct fsm *, fsm_state_t));

/*
 * Register a given state as the start state for an FSM. There may only be one
 * start state; this assignment displaces a previous start-state, if a previous
 * start state exists.
 */
void
fsm_setstart(struct fsm *fsm, fsm_state_t state);

/*
 * Unassign the start state, if any.
 */
void
fsm_clearstart(struct fsm *fsm);

/*
 * Find the start state for an FSM.
 * Returns 1 on success, or 0 if no start state is set.
 */
int
fsm_getstart(const struct fsm *fsm, fsm_state_t *start);

/*
 * Returns the number of states in the FSM.
 */
unsigned int
fsm_countstates(const struct fsm *fsm);

/*
 * Returns the number of edges in the FSM.
 */
unsigned int
fsm_countedges(const struct fsm *fsm);

/*
 * Merge two states. A new state is output to q.
 *
 * Formally, this defines an _equivalence relation_ between the two states.
 * These are joined and the language of the resulting FSM is a superset of
 * the given FSM; the FSM produced is a _quotient automaton_.
 *
 * Since the NFA in libfsm are in general Thompson NFA (i.e. with epsilon
 * transitions), merging states here preserves their epsilon edges. This
 * differs from Hopcroft & Ullman's definition of an equivalence relation,
 * which is done wrt the power set of each state.
 *
 * Returns 1 on success, or 0 on error; see errno.
 */
int
fsm_mergestates(struct fsm *fsm, fsm_state_t a, fsm_state_t b,
	fsm_state_t *q);

/*
 * Shuffle the state IDs in the FSM. This is mainly useful for testing.
 */
int
fsm_shuffle(struct fsm *fsm, unsigned seed);

/*
 * Reclaim memory when an FSM has significantly reduced its state count.
 *
 * Returns true if the vacuuming attempt succeeded (including deciding
 * to not do anything), false if realloc failed.
 */
int
fsm_vacuum(struct fsm *fsm);

#endif

