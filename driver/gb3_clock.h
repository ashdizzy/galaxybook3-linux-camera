/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef GB3_CLOCK_H
#define GB3_CLOCK_H

/* Chip identification only. Streaming requires rate-specific PLL settings. */
static inline bool gb3_id_clock_supported(unsigned long hz)
{
	return hz == 19200000UL || hz == 26000000UL;
}

#endif
