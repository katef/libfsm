/*
 * Copyright 2020 Scott Vokes
 *
 * See LICENCE for the full copyright terms.
 */

#include <stdlib.h>

#include <fsm/fsm.h>

#include "captest.h"

/* /a(bcd)e/ */

int main(void) {
	struct captest_single_fsm_test_info test_info = {
		"abcde",
		{
			{ 1, 4 },
		}
	};
	return captest_run_single(&test_info);
}
