/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __LINUX_HQSYSFS_H
#define __LINUX_HQSYSFS_H
/*
 * chime 5.15 stub: Xiaomi HQ hw-info sysfs does not exist in this
 * tree. FT8719/NT36672A touch drivers call hq_regiser_hw_info()
 * to publish panel/touch names; make it a no-op.
 */
enum hardware_id {
	HWID_CTP = 0,
	HWID_LCM,
	HWID_MAX,
};
static inline int hq_regiser_hw_info(enum hardware_id id, char *device_name)
{
	(void)id; (void)device_name;
	return 0;
}
#endif
