#include <assert.h>
#include <stdlib.h>

#include <fsm/fsm.h>
#include <fsm/exec.h>

/*
 * regression for when a is the last state, and the newly-created
 * merged state ends up at b's (now unused) fsm_state_t.
 */
int main(void)
{
	struct fsm *fsm;
	fsm_state_t q, end;
	const char *s = "xy";

	fsm = fsm_new(NULL);
	assert(fsm != NULL);

	assert(fsm_addstate_bulk(fsm, 3));
	assert(fsm_addedge_literal(fsm, 1, 2, 'x'));
	assert(fsm_addedge_literal(fsm, 0, 1, 'y'));
	fsm_setstart(fsm, 1);

	assert(fsm_mergestates(fsm, 2, 0, &q));
	assert(fsm_countstates(fsm) == 2);
	assert(q < fsm_countstates(fsm));

	fsm_setend(fsm, q, 1);

	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 0);
	s = "x";
	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);
	assert(end == q);

	fsm_free(fsm);

	return 0;
}
