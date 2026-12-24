// SPDX-License-Identifier: GPL-2.0
/*
 * SGM37603A high efficiency 3-string white LED driver (backlight).
 *
 * Datasheet: SG Micro SGM37603A rev A.2 (September 2021).  I2C address 0x36,
 * 12-bit brightness code split across 0x19 (bits 11:4) and 0x1A (bits 3:0).
 * Register compatible with the TI LM36923 the chime tree already supports, but
 * its brightness register pair differs (0x18/0x19 there, 0x1A/0x19 here), so it
 * gets its own driver rather than an ID in leds-lm3692x.c.
 */

#include <linux/delay.h>
#include <linux/device.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/leds.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/pm.h>
#include <linux/slab.h>

#define SGM37603A_NAME		"sgm37603a"

/* Registers (datasheet table 1) */
#define SGM37603A_REG_RESET		0x01
#define SGM37603A_REG_ENABLE		0x10
#define SGM37603A_REG_BRIGHT_CTRL	0x11
#define SGM37603A_REG_BRIGHT_MSB	0x19
#define SGM37603A_REG_BRIGHT_LSB	0x1A
#define SGM37603A_REG_FAULT		0x1F
#define SGM37603A_REG_ILED_MAX		0x1B

/* 0x01: software reset, self clearing */
#define SGM37603A_SOFT_RST		BIT(0)

/* 0x10: enable control.  Bits 4..0: RSD_FL, LED3_EN, LED2_EN, LED1_EN, DEV_EN */
#define SGM37603A_RSD_FL		BIT(4)
#define SGM37603A_LED3_EN		BIT(3)
#define SGM37603A_LED2_EN		BIT(2)
#define SGM37603A_LED1_EN		BIT(1)
#define SGM37603A_DEV_EN		BIT(0)
#define SGM37603A_EN_ALL		(SGM37603A_RSD_FL | SGM37603A_LED1_EN | \
					 SGM37603A_LED2_EN | SGM37603A_LED3_EN | \
					 SGM37603A_DEV_EN)

/* 0x11: brightness control.  LED_MOD[6:5]: 00 I2C, 01 PWM, 10/11 I2C x PWM */
#define SGM37603A_LED_MOD_MASK		(BIT(6) | BIT(5))
#define SGM37603A_LED_MOD_I2C		0
#define SGM37603A_LED_MOD_PWM		BIT(5)
#define SGM37603A_LED_MOD_MIX		(BIT(6) | BIT(5))
#define SGM37603A_RAMP_EN		BIT(4)
#define SGM37603A_BRIGHT_CTRL_RSVD	0x0f	/* bits 3..0 read as 0101 */

/* 0x1A: bits 7..4 reserved (read 1111), bits 3..0 = BRT_COD[3:0] */
#define SGM37603A_BRT_LSB_MASK		GENMASK(3, 0)
#define SGM37603A_BRT_LSB_RSVD		0xf0

#define SGM37603A_MAX_BRIGHTNESS	4095	/* 12-bit code, 0..4095 */
#define SGM37603A_DEFAULT_BRIGHTNESS	2047

struct sgm37603a {
	struct i2c_client *client;
	struct led_classdev led;
	struct mutex lock;
	u16 brightness;
	bool enabled;
};

static int sgm37603a_read(struct sgm37603a *bl, u8 reg, u8 *val)
{
	int ret = i2c_smbus_read_byte_data(bl->client, reg);

	if (ret < 0)
		return ret;
	*val = (u8)ret;
	return 0;
}

static int sgm37603a_write(struct sgm37603a *bl, u8 reg, u8 val)
{
	return i2c_smbus_write_byte_data(bl->client, reg, val);
}

/* 12-bit code: high byte first, then the low nibble (datasheet 0x19/0x1A). */
static int sgm37603a_set_brightness(struct sgm37603a *bl, u16 code)
{
	int ret;

	ret = sgm37603a_write(bl, SGM37603A_REG_BRIGHT_MSB, code >> 4);
	if (ret)
		return ret;

	return sgm37603a_write(bl, SGM37603A_REG_BRIGHT_LSB,
			       (code & SGM37603A_BRT_LSB_MASK) |
			       SGM37603A_BRT_LSB_RSVD);
}

static int sgm37603a_enable(struct sgm37603a *bl)
{
	int ret;

	ret = sgm37603a_write(bl, SGM37603A_REG_BRIGHT_CTRL,
			      SGM37603A_LED_MOD_I2C |
			      SGM37603A_BRIGHT_CTRL_RSVD);
	if (ret)
		return ret;

	ret = sgm37603a_write(bl, SGM37603A_REG_ENABLE, SGM37603A_EN_ALL);
	if (ret)
		return ret;

	bl->enabled = true;
	return 0;
}

static int sgm37603a_disable(struct sgm37603a *bl)
{
	int ret;

	/* Keep RSD_FL, drop DEV_EN and the three string enables. */
	ret = sgm37603a_write(bl, SGM37603A_REG_ENABLE, SGM37603A_RSD_FL);
	if (ret)
		return ret;

	bl->enabled = false;
	return 0;
}

static int sgm37603a_brightness_set(struct led_classdev *cdev,
				    enum led_brightness value)
{
	struct sgm37603a *bl = container_of(cdev, struct sgm37603a, led);
	int ret;

	mutex_lock(&bl->lock);

	bl->brightness = value;

	if (value == LED_OFF) {
		ret = sgm37603a_disable(bl);
	} else {
		if (!bl->enabled) {
			ret = sgm37603a_enable(bl);
			if (ret)
				goto out;
		}
		ret = sgm37603a_set_brightness(bl, value);
	}

out:
	mutex_unlock(&bl->lock);
	return ret;
}

static enum led_brightness sgm37603a_brightness_get(struct led_classdev *cdev)
{
	struct sgm37603a *bl = container_of(cdev, struct sgm37603a, led);

	return bl->enabled ? bl->brightness : LED_OFF;
}

static int sgm37603a_probe(struct i2c_client *client,
			    const struct i2c_device_id *id)
{
	struct device *dev = &client->dev;
	struct sgm37603a *bl;
	u8 fault;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_SMBUS_BYTE_DATA))
		return -EIO;

	bl = devm_kzalloc(dev, sizeof(*bl), GFP_KERNEL);
	if (!bl)
		return -ENOMEM;

	bl->client = client;
	mutex_init(&bl->lock);
	i2c_set_clientdata(client, bl);

	ret = sgm37603a_write(bl, SGM37603A_REG_RESET, SGM37603A_SOFT_RST);
	if (ret) {
		dev_err(dev, "software reset failed: %d\n", ret);
		return ret;
	}
	usleep_range(1000, 2000);

	ret = sgm37603a_read(bl, SGM37603A_REG_FAULT, &fault);
	if (!ret && (fault & 0x1f))
		dev_warn(dev, "fault flags set at probe: 0x%02x\n", fault);

	bl->led.name = "lcd-backlight";
	bl->led.max_brightness = SGM37603A_MAX_BRIGHTNESS;
	bl->led.brightness = SGM37603A_DEFAULT_BRIGHTNESS;
	bl->led.brightness_set_blocking = sgm37603a_brightness_set;
	bl->led.brightness_get = sgm37603a_brightness_get;
	bl->led.flags = LED_BRIGHT_HW_CHANGED;

	ret = devm_led_classdev_register(dev, &bl->led);
	if (ret) {
		dev_err(dev, "failed to register backlight: %d\n", ret);
		return ret;
	}

	bl->brightness = SGM37603A_DEFAULT_BRIGHTNESS;
	sgm37603a_brightness_set(&bl->led, bl->brightness);

	dev_info(dev, "SGM37603A backlight registered (max %d)\n",
		 SGM37603A_MAX_BRIGHTNESS);
	return 0;
}

static int sgm37603a_remove(struct i2c_client *client)
{
	struct sgm37603a *bl = i2c_get_clientdata(client);

	mutex_lock(&bl->lock);
	sgm37603a_disable(bl);
	mutex_unlock(&bl->lock);
	return 0;
}

static int __maybe_unused sgm37603a_suspend(struct device *dev)
{
	struct sgm37603a *bl = dev_get_drvdata(dev);

	mutex_lock(&bl->lock);
	if (bl->enabled)
		sgm37603a_disable(bl);
	mutex_unlock(&bl->lock);
	return 0;
}

static int __maybe_unused sgm37603a_resume(struct device *dev)
{
	struct sgm37603a *bl = dev_get_drvdata(dev);

	mutex_lock(&bl->lock);
	if (bl->brightness) {
		sgm37603a_enable(bl);
		sgm37603a_set_brightness(bl, bl->brightness);
	}
	mutex_unlock(&bl->lock);
	return 0;
}

static SIMPLE_DEV_PM_OPS(sgm37603a_pm_ops, sgm37603a_suspend,
			 sgm37603a_resume);

static const struct of_device_id sgm37603a_of_match[] = {
	{ .compatible = "qcom,sgm37603a_bl" },
	{ .compatible = "sgmicro,sgm37603a" },
	{ }
};
MODULE_DEVICE_TABLE(of, sgm37603a_of_match);

static const struct i2c_device_id sgm37603a_id[] = {
	{ SGM37603A_NAME, 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, sgm37603a_id);

static struct i2c_driver sgm37603a_driver = {
	.driver = {
		.name = SGM37603A_NAME,
		.of_match_table = sgm37603a_of_match,
		.pm = &sgm37603a_pm_ops,
	},
	.probe = sgm37603a_probe,
	.remove = sgm37603a_remove,
	.id_table = sgm37603a_id,
};
module_i2c_driver(sgm37603a_driver);

MODULE_DESCRIPTION("SGM37603A 3-string white LED backlight driver");
MODULE_LICENSE("GPL v2");
