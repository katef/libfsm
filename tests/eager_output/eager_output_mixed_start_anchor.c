#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include <re/re.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>

#include "utils.h"

/* Regression: This is a case that requires an anchored_start state set
 * rather than a single optional anchored_start state ID to link
 * correctly. */

int main(void)
{
	struct eager_output_test test = {
		.patterns =  {
			"(^|wax-)((?:banana|^apple))",
			"(^|wax-)(orange)",
		},
		.inputs = {
			{ .input = "banana", .expected_ids = { 1 } },
		},
	};

	return run_test(&test);
}
