// SPDX-License-Identifier: GPL-2.0-only
#include <stdbool.h>
#include <stdio.h>
#include "../driver/gb3_clock.h"

int main(void)
{
	static const struct {
		unsigned long hz;
		bool expected;
	} cases[] = {
		{ 0, false }, { 19199999, false }, { 19200000, true },
		{ 19200001, false }, { 24000000, false }, { 25999999, false },
		{ 26000000, true }, { 26000001, false },
	};

	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
		if (gb3_id_clock_supported(cases[i].hz) != cases[i].expected) {
			fprintf(stderr, "FAIL clock check at %lu Hz\n", cases[i].hz);
			return 1;
		}
	}
	puts("PASS identification clock checks (8 cases)");
	return 0;
}
