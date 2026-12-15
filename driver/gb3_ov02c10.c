// SPDX-License-Identifier: GPL-2.0-only
/* Galaxy Book3 Pro 360: first-stage OV02C10 sensor identification. */
#include <linux/acpi.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dmi.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>

#include "gb3_clock.h"

#define GB3_CHIP_ID 0x5602

static int gb3_read_id(struct i2c_client *client)
{
	u8 reg[] = { 0x30, 0x0a };
	u8 data[2];
	struct i2c_msg transaction[] = {
		{ .addr = client->addr, .len = sizeof(reg), .buf = reg },
		{ .addr = client->addr, .flags = I2C_M_RD,
		  .len = sizeof(data), .buf = data },
	};
	int ret;
	u16 id;

	/* Keep the register address and big-endian read on one transaction. */
	ret = i2c_transfer(client->adapter, transaction, ARRAY_SIZE(transaction));
	if (ret != ARRAY_SIZE(transaction))
		return dev_err_probe(&client->dev, ret < 0 ? ret : -EIO,
				     "cannot read chip ID\n");

	id = (data[0] << 8) | data[1];
	if (id != GB3_CHIP_ID)
		return dev_err_probe(&client->dev, -ENODEV,
				     "unexpected sensor ID 0x%04x\n", id);

	return 0;
}

static int gb3_probe(struct i2c_client *client)
{
	struct regulator_bulk_data rails[] = {
		{ .supply = "dovdd" },
		{ .supply = "avdd" },
		{ .supply = "dvdd" },
	};
	struct device *dev = &client->dev;
	struct gpio_desc *reset;
	struct clk *mclk;
	unsigned long rate;
	int enabled = 0;
	int ret, off;

	if (!dmi_match(DMI_PRODUCT_NAME, "960QFG"))
		return -ENODEV;
	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -EOPNOTSUPP;

	mclk = devm_clk_get(dev, NULL);
	if (IS_ERR(mclk))
		return dev_err_probe(dev, PTR_ERR(mclk), "missing sensor clock\n");
	rate = clk_get_rate(mclk);
	if (!gb3_id_clock_supported(rate))
		return dev_err_probe(dev, -EINVAL,
				     "unsupported external clock %lu Hz\n", rate);

	dev_info(dev, "sensor identification with %lu Hz external clock\n",
		 rate);

	reset = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(reset))
		return dev_err_probe(dev, PTR_ERR(reset), "reset GPIO unavailable\n");

	/* Probe-local storage: release all regulator handles before returning. */
	ret = regulator_bulk_get(dev, ARRAY_SIZE(rails), rails);
	if (ret)
		return dev_err_probe(dev, ret, "sensor supplies unavailable\n");

	ret = clk_prepare_enable(mclk);
	if (ret) {
		dev_err_probe(dev, ret, "cannot enable sensor clock\n");
		goto free_rails;
	}
	/* Track each successful enable, including partial startup. */
	while (enabled < ARRAY_SIZE(rails)) {
		ret = regulator_enable(rails[enabled].consumer);
		if (ret) {
			dev_err_probe(dev, ret, "cannot enable %s\n",
				      rails[enabled].supply);
			goto power_down;
		}
		enabled++;
	}

	usleep_range(2000, 2500);
	gpiod_set_value_cansleep(reset, 0);
	usleep_range(5000, 6000);
	ret = gb3_read_id(client);
	gpiod_set_value_cansleep(reset, 1);
power_down:
	/* Bulk disable may re-enable earlier rails on error. Never force off
	 * shared supplies or retry a possibly consumed enable reference.
	 */
	while (enabled) {
		enabled--;
		off = regulator_disable(rails[enabled].consumer);
		if (off) {
			dev_err(dev, "%s disable failed (%d), power state unknown\n",
				rails[enabled].supply, off);
			if (!ret)
				ret = off;
		}
	}
	clk_disable_unprepare(mclk);
free_rails:
	regulator_bulk_free(ARRAY_SIZE(rails), rails);
	if (!ret)
		dev_info(dev, "OV02C10 identified (0x%04x)\n", GB3_CHIP_ID);
	return ret;
}

/* Deliberately omit automatic module aliases during hardware bring-up. */
static const struct acpi_device_id gb3_acpi_ids[] = {
	{ "OVTI02C1" },
	{ }
};

static struct i2c_driver gb3_driver = {
	.driver = {
		.name = "gb3_ov02c10",
		.acpi_match_table = gb3_acpi_ids,
	},
	.probe = gb3_probe,
};
module_i2c_driver(gb3_driver);

MODULE_DESCRIPTION("Samsung 960QFG OV02C10 identification driver");
MODULE_VERSION("0.2.1");
MODULE_LICENSE("GPL");
