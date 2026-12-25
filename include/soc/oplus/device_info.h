/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal standalone stub for the OPLUS device_info header.
 *
 * In the OPLUS workspace this lives at
 * vendor/oplus/kernel/device_info/device_info/device_info.h and backs the
 * /proc/devinfo/ nodes. That tree is not part of this standalone port, so the
 * two registration helpers are stubbed out: the drivers that call them
 * (ufs-qcom, sdhci-msm, fan53870, oplus display) only log the return value.
 */
#ifndef _OPLUS_DEVICE_INFO_H
#define _OPLUS_DEVICE_INFO_H

#include <linux/types.h>
#include <linux/errno.h>

struct mmc_host;

static inline int register_device_proc(char *key, char *value, char *vendor)
{
	return -ENODEV;
}

static inline int register_device_proc_for_emmc(const char *key,
						const char *value,
						struct mmc_host *mmc)
{
	return -ENODEV;
}

static inline void set_device_type_for_mmc(void)
{
}

#endif /* _OPLUS_DEVICE_INFO_H */
