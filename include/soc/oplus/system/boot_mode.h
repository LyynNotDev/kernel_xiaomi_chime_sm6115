/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _SOC_OPLUS_SYSTEM_BOOT_MODE_H
#define _SOC_OPLUS_SYSTEM_BOOT_MODE_H

#ifdef CONFIG_OPLUS_SYSTEM_KERNEL
#include <soc/oplus/boot/boot_mode.h>
#else
/* Vendor header lives in the OPLUS workspace, absent standalone.
 * i2c-msm-geni only compares against these, with boot_mode
 * hardcoded to NORMAL, so distinct local values are enough. */
enum {
	MSM_BOOT_MODE__NORMAL = 0,
	MSM_BOOT_MODE__RECOVERY,
	MSM_BOOT_MODE__SILENCE,
	MSM_BOOT_MODE__SAU,
	MSM_BOOT_MODE__CHARGE,
};
#endif

#endif
