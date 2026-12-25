/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Minimal OPLUS audio-switch header.
 *
 * The OPLUS fsa4480 driver includes this for the charger glink notifier hooks
 * used by their WAS4783 support. This tree does not carry the OPLUS charger
 * stack, so the hooks are stubbed out; CONFIG_OPLUS_AUDIO_SWITCH_GLINK is not
 * set and nothing else from the header is referenced.
 */
#ifndef __OPLUS_AUDIO_SWITCH_H__
#define __OPLUS_AUDIO_SWITCH_H__

#include <linux/notifier.h>
#include <linux/errno.h>

#if IS_ENABLED(CONFIG_OPLUS_AUDIO_SWITCH_GLINK)
int register_chg_glink_notifier(struct notifier_block *nb);
int unregister_chg_glink_notifier(struct notifier_block *nb);
#else
static inline int register_chg_glink_notifier(struct notifier_block *nb)
{
	return -ENODEV;
}

static inline int unregister_chg_glink_notifier(struct notifier_block *nb)
{
	return -ENODEV;
}
#endif
#endif /* __OPLUS_AUDIO_SWITCH_H__ */
