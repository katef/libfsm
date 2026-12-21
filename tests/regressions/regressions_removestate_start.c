#include <assert.h>
#include <stdlib.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>
#include <fsm/exec.h>

/*
 * regression for when the last state is the start state
 */
int main(void)
{
	struct fsm *fsm;
	fsm_state_t start, end;
	const char *s = "a";

	fsm = fsm_new(NULL);
	assert(fsm != NULL);

	assert(fsm_addstate_bulk(fsm, 3));
	assert(fsm_addedge_literal(fsm, 2, 1, 'a'));

	fsm_setstart(fsm, 2);
	fsm_setend(fsm, 1, 1);

	assert(fsm_removestate(fsm, 0));
	assert(fsm_countstates(fsm) == 2);

	assert(fsm_getstart(fsm, &start) && start == 0);

	assert(fsm_exec(fsm, fsm_sgetc, &s, &end, NULL) == 1);
	assert(end == 1);

	fsm_free(fsm);

	return 0;
}
