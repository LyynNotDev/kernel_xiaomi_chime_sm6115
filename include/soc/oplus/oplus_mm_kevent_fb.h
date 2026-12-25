/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Minimal standalone stub for the OPLUS multimedia feedback header.
 * The real one lives at vendor/oplus/kernel/multimedia/feedback/.
 * Consumers here only reach for the kevent helper under OPLUS configs that
 * are disabled in chime_GKI.config, so declare nothing beyond a guard.
 */
#ifndef _OPLUS_MM_KEVENT_FB_H
#define _OPLUS_MM_KEVENT_FB_H

#include <linux/types.h>

#endif /* _OPLUS_MM_KEVENT_FB_H */
