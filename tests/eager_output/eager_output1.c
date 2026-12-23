#include <stdbool.h>
#include <stdio.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>

#include "utils.h"

int main(void)
{
	struct eager_output_test test = {
		.patterns =  { "abc" },
		.inputs = {
			{ .input = "abc", .expected_ids = { 1 } },
		},
	};
	return run_test(&test);
}
