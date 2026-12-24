#include <assert.h>
#include <stdlib.h>
#include <stdio.h>

#include <re/re.h>

#include <fsm/fsm.h>
#include <fsm/exec.h>
#include <fsm/transform.h>

/*
 * This is an NFA that has more states than the DFA produced by fsm_determinise.
 * state_limit is the maximum allowed state count for the DFA, it doesn't apply
 * for the NFA.
 */
int main(void)
{
	const char *re = "^(?:abc|abd|abe|abf)$";
	size_t n;

	{
		const char *s = re;
		struct fsm *fsm;

		fsm = re_comp(RE_PCRE, fsm_sgetc, &s, NULL, 0, NULL);
		assert(fsm != NULL);

		if (fsm_determinise_with_limit(fsm, 0) != FSM_DETERMINISE_OK) {
			abort();
		}

		/* once to find the number of DFA states */
		n = fsm_countstates(fsm);

		fsm_free(fsm);
	}

	{
		const char *s = re;
		struct fsm *fsm;

		fsm = re_comp(RE_PCRE, fsm_sgetc, &s, NULL, 0, NULL);
		assert(fsm != NULL);
		assert(fsm_countstates(fsm) > n);

		/* again to test the limit enforcing */
		if (fsm_determinise_with_limit(fsm, n) != FSM_DETERMINISE_OK) {
			abort();
		}

		assert(fsm_countstates(fsm) == n);

		fsm_free(fsm);
	}

	return EXIT_SUCCESS;
}

