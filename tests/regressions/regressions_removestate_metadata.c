#include <assert.h>
#include <stdlib.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>
#include <fsm/exec.h>

static void
eager_cb(fsm_output_id_t id, void *opaque)
{
	fsm_output_id_t *got = opaque;
	*got = id;
}

/*
 * regression for removing a state that has endids attached
 */
int main(void)
{
	struct fsm *fsm;
	fsm_end_id_t id;
	fsm_output_id_t got = 0;
	fsm_state_t end;
	const char *s = "a";

	fsm = fsm_new(NULL);
	assert(fsm != NULL);

	assert(fsm_addstate_bulk(fsm, 3));
	assert(fsm_addedge_literal(fsm, 1, 2, 'a'));

	fsm_setstart(fsm, 1);
	fsm_setend(fsm, 2, 1);
	assert(fsm_endid_set(fsm, 2, 7));
	assert(fsm_eager_output_set(fsm, 2, 5));

	assert(fsm_removestate(fsm, 0));
	assert(fsm_countstates(fsm) == 2);

	assert(fsm_endid_count(fsm, 0) == 1);
	assert(fsm_endid_get(fsm, 0, 1, &id) == 1 && id == 7);

	fsm_eager_output_set_cb(fsm, eager_cb, &got);
	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);
	assert(end == 0);
	assert(got == 5);

	fsm_free(fsm);

	return 0;
}
