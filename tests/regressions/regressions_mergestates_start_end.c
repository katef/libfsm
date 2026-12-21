#include <assert.h>
#include <stdlib.h>

#include <fsm/fsm.h>
#include <fsm/eager.h>
#include <fsm/endid.h>
#include <fsm/exec.h>

static void
eager_cb(fsm_output_id_t id, void *opaque)
{
	fsm_output_id_t *got = opaque;
	*got = id;
}

/*
 * fsm_mergestates(fsm, a, b) gives a quotient automaton,
 * where the language is supposed to be a superset of each operand's.
 *
 * when b is a start state, a must become the start state.
 * when b is an end state, a must inherit its end ids.
 * when b has eager outputs, a must inherit those too.
 */
int main(void)
{
	struct fsm *fsm;
	fsm_state_t q, start, end;
	fsm_end_id_t id;
	fsm_output_id_t got;
	const char *s;

	fsm = fsm_new(NULL);
	assert(fsm != NULL);
	assert(fsm_addstate_bulk(fsm, 3));
	assert(fsm_addedge_literal(fsm, 0, 2, 'x'));
	fsm_setstart(fsm, 0);
	fsm_setend(fsm, 2, 1);

	assert(fsm_mergestates(fsm, 1, 0, &q));
	assert(fsm_getstart(fsm, &start) && start == q);

	s = "x";
	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);

	fsm_free(fsm);

	fsm = fsm_new(NULL);
	assert(fsm != NULL);
	assert(fsm_addstate_bulk(fsm, 4));
	assert(fsm_addedge_literal(fsm, 0, 1, 'x'));
	fsm_setstart(fsm, 0);
	fsm_setend(fsm, 1, 1);
	assert(fsm_endid_set(fsm, 1, 7));

	assert(fsm_mergestates(fsm, 2, 1, &q));

	s = "x";
	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);
	assert(end == q);

	assert(fsm_endid_count(fsm, q) == 1);
	assert(fsm_endid_get(fsm, q, 1, &id) && id == 7);

	fsm_free(fsm);

	fsm = fsm_new(NULL);
	assert(fsm != NULL);
	assert(fsm_addstate_bulk(fsm, 5));
	assert(fsm_addedge_literal(fsm, 0, 1, 'x'));
	assert(fsm_addedge_literal(fsm, 1, 2, 'y'));
	fsm_setstart(fsm, 0);
	fsm_setend(fsm, 2, 1);
	assert(fsm_eager_output_set(fsm, 1, 5));

	assert(fsm_mergestates(fsm, 3, 1, &q));
	assert(fsm_eager_output_count(fsm, q) == 1);

	got = 0;
	fsm_eager_output_set_cb(fsm, eager_cb, &got);
	s = "xy";
	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);
	assert(got == 5);

	fsm_free(fsm);

	return 0;
}
