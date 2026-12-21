#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include <re/re.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>

#include "utils.h"

int main(void)
{
	struct eager_output_test test = {
		.patterns =  { "abcde$" },
		.inputs = {
			{ .input = "abcde", .expected_ids = { 1 } },
			{ .input = "Xabcde", .expected_ids = { 1 } },
		},
	};
	return run_test(&test);
}
