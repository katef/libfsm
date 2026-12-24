/*
 * Copyright 2008-2026 Katherine Flavel
 *
 * See LICENCE for the full copyright terms.
 */

#ifndef FSM_ENDID_H
#define FSM_ENDID_H

/*
 * FSMs can optionally have an opaque numeric identifier associated
 * with their end states. These can be used to determine which of
 * the original FSM(s) matched when executing a combined FSM.
 */
typedef unsigned int fsm_end_id_t;

#define FSM_END_ID_MAX UINT_MAX

/*
 * Associate a numeric ID with the end states in an fsm.
 * This can be used to track which of the original fsms matched
 * input when multiple fsms are combined.
 *
 * These will be preserved through the following operations:
 * - determinise
 * - union
 * - concat
 * - ...
 *
 * Returns 1 on success, 0 on error.
 */
int
fsm_setendid(struct fsm *fsm, fsm_end_id_t id);

/*
 * Associate a numeric ID with a specific end state in an fsm.
 * Returns 1 on success, 0 on error.
 */
int
fsm_endid_set(struct fsm *fsm, fsm_state_t end_state, fsm_end_id_t id);

/*
 * Get the end IDs associated with an end state, if any.
 * id_buf is expected to have enough cells (according to id_buf_count)
 * to store all the end IDs. You can find this with fsm_endid_count().
 *
 * The end IDs in the buffer are sorted and do not have duplicates.
 *
 * A state with no end IDs set is considered equivalent to a state
 * that has the empty set, this API does not distinguish these cases.
 * This is not an error.
 *
 * It is an error to attempt to get end IDs associated with a state
 * that is not marked as an end state.
 *
 * Returns 0 if there is not enough space in id_buf for the
 * end IDs, or 1 if zero or more end IDs were returned.
 */
int
fsm_endid_get(const struct fsm *fsm, fsm_state_t end_state,
	size_t id_buf_count, fsm_end_id_t *id_buf);

/*
 * Get the number of end IDs associated with an end state.
 */
size_t
fsm_endid_count(const struct fsm *fsm, fsm_state_t end_state);

/*
 * Append src_state's end ids into dst_state.
 * The end ids are left in src_state unchanged.
 */
int
fsm_endid_copy(struct fsm *fsm, fsm_state_t dst_state, fsm_state_t src_state);

/*
 * Callback function to remap the end ids of a state.  This function can
 * remap to fewer end ids, but cannot add additional end ids, and cannot
 * remove all end ids from a state.
 *
 * Arguments:
 *   state         The fsm state.  This will be an end state, and will have
 *                 at least one endid.
 *   num_ids       The number of end ids.
 *   endids        An array of end ids
 *   num_written   The number of end ids after remap() returns.  This must
 *                 be in the range: 0 < *num_written <= num_ids.
 *   opaque        opaque user-defined data passed to remap()
 *
 * Return value
 *   0             indicates that the remapping should stop
 *   non-zero      remapping should continue
 */
typedef int
fsm_endid_remap_fun(fsm_state_t state, size_t num_ids,
	fsm_end_id_t *endids, size_t *num_written, void *opaque);

/*
 * Remaps all end states with endids.  remap function is called for any
 * state with endids.  See the fsm_endid_remap_fun typedef for the
 * requirements of this function.
 *
 * Arguments
 *   fsm          The fsm being remapped
 *   remap        The function called to remap end ids
 *   opaque       The opaque user defined data passed to the remap function
 *
 * Return value
 *   0            remapping stopped by the remap function returning 0
 *   1            remapping finished without stopping
 */
int
fsm_mapendids(struct fsm * fsm, fsm_endid_remap_fun remap, void *opaque);

/*
 * Remaps endids by adding a constant delta to them.
 * Note that this will wrap around as an unsigned integer,
 * with the max value given by FSM_END_ID_MAX.
 */
void
fsm_increndids(struct fsm * fsm, int delta);

#endif

