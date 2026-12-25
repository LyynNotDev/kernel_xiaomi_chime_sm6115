/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal standalone stub for the OPLUS boot_mode header.
 *
 * The real header lives in vendor/oplus/kernel/boot/include. Only
 * leds_aw210xx.c needs it, and only to compare get_boot_mode() against the
 * two power-off-charging constants it defines itself. Report normal boot.
 */
#ifndef _OPLUS_BOOT_MODE_H
#define _OPLUS_BOOT_MODE_H

static inline int get_boot_mode(void)
{
	return 0;
}

#endif /* _OPLUS_BOOT_MODE_H */
