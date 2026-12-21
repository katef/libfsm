#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

#include <re/re.h>

#include <fsm/fsm.h>
#include <fsm/endid.h>
#include <fsm/eager.h>

#include "utils.h"

/* Fuzzer regresison */
int main(void)
{
	struct eager_output_test test = {
		.patterns =  { "ab", "" },
		.inputs = {
			{ .input = "ab", .expected_ids = { 1, 2 } },
		},
	};
	return run_test(&test);
}
