/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __LINUX_SPI_SPI_GENI_QCOM_H
#define __LINUX_SPI_SPI_GENI_QCOM_H
/*
 * chime 5.15: spi-msm-geni.c defines this struct privately and
 * reads it from spi_device.controller_data. Touch drivers need
 * the layout to set CS clock delay; keep it identical.
 */
#include <linux/types.h>
struct spi_geni_qcom_ctrl_data {
	u32 spi_cs_clk_delay;
	u32 spi_inter_words_delay;
};
#endif
