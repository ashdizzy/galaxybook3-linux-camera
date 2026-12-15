// SPDX-License-Identifier: GPL-2.0-only
/* Galaxy Book3 Pro 360: OV02C10 sensor. */
#include <linux/acpi.h>
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/dmi.h>
#include <linux/gpio/consumer.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/regulator/consumer.h>

#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>
#include <media/v4l2-fwnode.h>
#include "gb3_clock.h"
#include "gb3_regs.h"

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


struct gb3_power {
	struct regulator_bulk_data rails[3];
	struct gpio_desc *reset;
	struct clk *mclk;
	unsigned long rate;
	unsigned int enabled;
	bool fault;
};

static int gb3_acquire(struct i2c_client *client, struct gb3_power *p)
{
	struct device *dev = &client->dev;

	if (!dmi_match(DMI_PRODUCT_NAME, "960QFG"))
		return -ENODEV;
	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -EOPNOTSUPP;

	p->mclk = devm_clk_get(dev, NULL);
	if (IS_ERR(p->mclk))
		return dev_err_probe(dev, PTR_ERR(p->mclk), "missing sensor clock\n");
	p->rate = clk_get_rate(p->mclk);
	if (!gb3_id_clock_supported(p->rate))
		return dev_err_probe(dev, -EINVAL, "unsupported clock %lu\n", p->rate);

	p->reset = devm_gpiod_get_optional(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(p->reset))
		return dev_err_probe(dev, PTR_ERR(p->reset), "reset unavailable\n");

	p->rails[0].supply = "dovdd";
	p->rails[1].supply = "avdd";
	p->rails[2].supply = "dvdd";
	return devm_regulator_bulk_get(dev, ARRAY_SIZE(p->rails), p->rails);
}

/* Never retry a possibly consumed enable reference or force shared rails off. */
static int gb3_off(struct i2c_client *client, struct gb3_power *p, int ret)
{
	if (p->enabled == ARRAY_SIZE(p->rails))
		gpiod_set_value_cansleep(p->reset, 1);
	while (p->enabled) {
		struct regulator_bulk_data *r = &p->rails[--p->enabled];
		int off = regulator_disable(r->consumer);

		if (off) {
			p->fault = true;
			dev_err(&client->dev, "cannot disable %s (%d); power unknown\n",
				r->supply, off);
			if (!ret)
				ret = off;
		}
	}
	clk_disable_unprepare(p->mclk);
	return ret;
}

static int gb3_on(struct i2c_client *client, struct gb3_power *p)
{
	int ret;

	if (p->fault || p->enabled || clk_get_rate(p->mclk) != p->rate)
		return -EIO;
	ret = clk_prepare_enable(p->mclk);
	if (ret)
		return ret;
	while (p->enabled < ARRAY_SIZE(p->rails)) {
		ret = regulator_enable(p->rails[p->enabled].consumer);
		if (ret)
			return gb3_off(client, p, ret);
		p->enabled++;
	}
	usleep_range(2000, 2500);
	gpiod_set_value_cansleep(p->reset, 0);
	usleep_range(5000, 6000);
	ret = gb3_read_id(client);
	return ret ? gb3_off(client, p, ret) : 0;
}

static int gb3_identify(struct i2c_client *client, struct gb3_power *p)
{
	int ret = gb3_on(client, p);

	if (ret)
		return ret;
	ret = gb3_off(client, p, 0);
	if (!ret)
		dev_info(&client->dev, "OV02C10 identified (0x%04x)\n", GB3_CHIP_ID);
	return ret;
}

static int gb3_write(struct i2c_client *client, u16 addr, u16 value, int bytes)
{
	u8 buf[] = { addr >> 8, addr, bytes == 1 ? value : value >> 8, value };
	int ret = i2c_master_send(client, buf, bytes + 2);

	return ret == bytes + 2 ? 0 : (ret < 0 ? ret : -EIO);
}

static int gb3_program_mode(struct i2c_client *client, unsigned long hz, int lanes)
{
	const struct gb3_reg *lane;
	unsigned int count, i;
	u16 pll;
	int ret;

	if (!gb3_id_clock_supported(hz) || (lanes != 1 && lanes != 2))
		return -EINVAL;
	lane = lanes == 1 ? gb3_one_lane : gb3_two_lane;
	count = lanes == 1 ? ARRAY_SIZE(gb3_one_lane) : ARRAY_SIZE(gb3_two_lane);
	for (i = 0; i < ARRAY_SIZE(gb3_common); i++) {
		ret = gb3_write(client, gb3_common[i].addr, gb3_common[i].value, 1);
		if (ret)
			return ret;
	}
	for (i = 0; i < count; i++) {
		ret = gb3_write(client, lane[i].addr, lane[i].value, 1);
		if (ret)
			return ret;
	}
	/* OP and VT multipliers from Felipe Calliari's 26 MHz measurements. */
	pll = hz == 26000000 ? 0x0127 : 0x0190;
	ret = gb3_write(client, 0x0304, pll, 2);
	return ret ? ret : gb3_write(client, 0x0315, pll, 2);
}


static int gb3_start(struct i2c_client *client, struct gb3_power *p,
		     int lanes, u16 exposure, u16 gain)
{
	int ret = gb3_on(client, p);

	if (ret)
		return ret;
	ret = gb3_program_mode(client, p->rate, lanes);
	if (!ret)
		ret = gb3_write(client, 0x3501, exposure, 2);
	if (!ret)
		ret = gb3_write(client, 0x3508, gain << 4, 2);
	if (!ret)
		ret = gb3_write(client, 0x0100, 1, 1);
	return ret ? gb3_off(client, p, ret) : 0;
}

static int gb3_stop(struct i2c_client *client, struct gb3_power *p)
{
	int ret = gb3_write(client, 0x0100, 0, 1);

	return gb3_off(client, p, ret);
}

/* V4L2 integration */
#define GB3_WIDTH 1928
#define GB3_HEIGHT 1092
#define GB3_CODE MEDIA_BUS_FMT_SGRBG10_1X10

struct gb3_sensor {
	struct gb3_power power;
	struct v4l2_subdev sd;
	struct media_pad pad;
	struct v4l2_ctrl_handler controls;
	struct v4l2_ctrl *exposure, *gain;
	s64 link;
	int lanes;
	bool streaming;
};

static struct gb3_sensor *gb3_sensor(struct v4l2_subdev *sd)
{
	return container_of(sd, struct gb3_sensor, sd);
}

static int gb3_endpoint(struct gb3_sensor *s, struct device *dev)
{
	struct v4l2_fwnode_endpoint cfg = { .bus_type = V4L2_MBUS_CSI2_DPHY };
	struct fwnode_handle *ep;
	unsigned int i;
	int ret;

	ep = fwnode_graph_get_endpoint_by_id(dev_fwnode(dev), 0, 0, 0);
	if (!ep)
		return -EPROBE_DEFER;
	ret = v4l2_fwnode_endpoint_alloc_parse(ep, &cfg);
	fwnode_handle_put(ep);
	if (ret)
		return ret;
	s->lanes = cfg.bus.mipi_csi2.num_data_lanes;
	s->link = s->power.rate == 26000000 ? 399479167 : 400000000;
	ret = -EINVAL;
	if (s->lanes == 1 || s->lanes == 2) {
		/* Linux 7.0 IPU bridge lists only the nominal 400 MHz mode. */
		for (i = 0; i < cfg.nr_of_link_frequencies; i++)
			if (cfg.link_frequencies[i] == s->link ||
			    cfg.link_frequencies[i] == 400000000)
				ret = 0;
	}
	v4l2_fwnode_endpoint_free(&cfg);
	return ret;
}

static int gb3_code(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
		    struct v4l2_subdev_mbus_code_enum *code)
{
	if (code->pad || code->index)
		return -EINVAL;
	code->code = GB3_CODE;
	return 0;
}

static int gb3_size(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
		    struct v4l2_subdev_frame_size_enum *size)
{
	if (size->pad || size->index || size->code != GB3_CODE)
		return -EINVAL;
	size->min_width = size->max_width = GB3_WIDTH;
	size->min_height = size->max_height = GB3_HEIGHT;
	return 0;
}

static int gb3_format(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
		      struct v4l2_subdev_format *fmt)
{
	if (fmt->pad || fmt->stream)
		return -EINVAL;
	fmt->format = (struct v4l2_mbus_framefmt) {
		.width = GB3_WIDTH, .height = GB3_HEIGHT, .code = GB3_CODE,
		.field = V4L2_FIELD_NONE, .colorspace = V4L2_COLORSPACE_RAW,
		.quantization = V4L2_QUANTIZATION_FULL_RANGE,
	};
	*v4l2_subdev_state_get_format(st, 0) = fmt->format;
	return 0;
}

static int gb3_init_state(struct v4l2_subdev *sd, struct v4l2_subdev_state *st)
{
	struct v4l2_subdev_format fmt = { 0 };

	return gb3_format(sd, st, &fmt);
}

static int gb3_selection(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
			 struct v4l2_subdev_selection *sel)
{
	if (sel->pad)
		return -EINVAL;
	switch (sel->target) {
	case V4L2_SEL_TGT_CROP:
	case V4L2_SEL_TGT_NATIVE_SIZE:
	case V4L2_SEL_TGT_CROP_DEFAULT:
	case V4L2_SEL_TGT_CROP_BOUNDS:
		sel->r = (struct v4l2_rect) { 0, 0, GB3_WIDTH, GB3_HEIGHT };
		return 0;
	default:
		return -EINVAL;
	}
}

static int gb3_ctrl(struct v4l2_ctrl *ctrl)
{
	struct gb3_sensor *s = container_of(ctrl->handler, struct gb3_sensor, controls);
	struct i2c_client *client = v4l2_get_subdevdata(&s->sd);

	if (!s->streaming)
		return 0;
	if (ctrl->id == V4L2_CID_EXPOSURE)
		return gb3_write(client, 0x3501, ctrl->val, 2);
	if (ctrl->id == V4L2_CID_ANALOGUE_GAIN)
		return gb3_write(client, 0x3508, ctrl->val << 4, 2);
	return -EINVAL;
}

static const struct v4l2_ctrl_ops gb3_ctrl_ops = { .s_ctrl = gb3_ctrl };

static int gb3_controls(struct gb3_sensor *s)
{
	struct v4l2_ctrl_handler *h = &s->controls;
	struct v4l2_fwnode_device_properties props;
	struct v4l2_ctrl *freq;
	int pixels = div_u64(s->link * 2 * s->lanes, 10);
	int vts = 1164 * s->lanes;
	int ret;

	ret = v4l2_ctrl_handler_init(h, 8);
	if (ret)
		return ret;
	freq = v4l2_ctrl_new_int_menu(h, NULL, V4L2_CID_LINK_FREQ, 0, 0, &s->link);
	if (freq)
		freq->flags |= V4L2_CTRL_FLAG_READ_ONLY;
	v4l2_ctrl_new_std(h, NULL, V4L2_CID_PIXEL_RATE, pixels, pixels, 1, pixels);
	v4l2_ctrl_new_std(h, NULL, V4L2_CID_HBLANK, 352, 352, 1, 352);
	v4l2_ctrl_new_std(h, NULL, V4L2_CID_VBLANK, vts - GB3_HEIGHT,
			  vts - GB3_HEIGHT, 1, vts - GB3_HEIGHT);
	s->exposure = v4l2_ctrl_new_std(h, &gb3_ctrl_ops, V4L2_CID_EXPOSURE,
					4, vts - 8, 1, 1000);
	s->gain = v4l2_ctrl_new_std(h, &gb3_ctrl_ops, V4L2_CID_ANALOGUE_GAIN,
				    16, 248, 1, 16);
	if (h->error)
		return h->error;
	ret = v4l2_fwnode_device_parse(s->sd.dev, &props);
	if (ret)
		return ret;
	ret = v4l2_ctrl_new_fwnode_properties(h, NULL, &props);
	if (ret)
		return ret;
	s->sd.ctrl_handler = h;
	s->sd.state_lock = h->lock;
	return h->error;
}

static int gb3_enable(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
		      u32 pad, u64 mask)
{
	struct gb3_sensor *s = gb3_sensor(sd);
	int ret;

	if (pad || mask != 1)
		return -EINVAL;
	ret = gb3_start(v4l2_get_subdevdata(sd), &s->power, s->lanes,
			s->exposure->val, s->gain->val);
	if (!ret)
		s->streaming = true;
	return ret;
}

static int gb3_disable(struct v4l2_subdev *sd, struct v4l2_subdev_state *st,
		       u32 pad, u64 mask)
{
	struct gb3_sensor *s = gb3_sensor(sd);

	if (pad || mask != 1)
		return -EINVAL;
	if (!s->streaming)
		return 0;
	s->streaming = false;
	return gb3_stop(v4l2_get_subdevdata(sd), &s->power);
}

static const struct v4l2_subdev_pad_ops gb3_pad_ops = {
	.enum_mbus_code = gb3_code,
	.enum_frame_size = gb3_size,
	.get_fmt = v4l2_subdev_get_fmt,
	.set_fmt = gb3_format,
	.get_selection = gb3_selection,
	.enable_streams = gb3_enable,
	.disable_streams = gb3_disable,
};
static const struct v4l2_subdev_video_ops gb3_video_ops = {
	.s_stream = v4l2_subdev_s_stream_helper,
};
static const struct v4l2_subdev_ops gb3_ops = {
	.pad = &gb3_pad_ops, .video = &gb3_video_ops,
};
static const struct v4l2_subdev_internal_ops gb3_internal = {
	.init_state = gb3_init_state,
};

static int gb3_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct gb3_sensor *s;
	int ret;

	s = devm_kzalloc(dev, sizeof(*s), GFP_KERNEL);
	if (!s)
		return -ENOMEM;
	ret = gb3_acquire(client, &s->power);
	if (ret)
		return dev_err_probe(dev, ret, "sensor resources unavailable\n");
	ret = gb3_endpoint(s, dev);
	if (ret)
		return dev_err_probe(dev, ret, "CSI-2 endpoint unavailable or unsupported\n");
	ret = gb3_identify(client, &s->power);
	if (ret)
		return dev_err_probe(dev, ret, "identification cycle failed\n");

	v4l2_i2c_subdev_init(&s->sd, client, &gb3_ops);
	/* Userspace derives the sensor model from the I2C entity name. */
	v4l2_i2c_subdev_set_name(&s->sd, client, "ov02c10", NULL);
	s->sd.internal_ops = &gb3_internal;
	s->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	s->sd.entity.function = MEDIA_ENT_F_CAM_SENSOR;
	s->pad.flags = MEDIA_PAD_FL_SOURCE;
	ret = gb3_controls(s);
	if (ret)
		goto controls;
	ret = media_entity_pads_init(&s->sd.entity, 1, &s->pad);
	if (ret)
		goto controls;
	ret = v4l2_subdev_init_finalize(&s->sd);
	if (ret)
		goto entity;
	ret = v4l2_async_register_subdev_sensor(&s->sd);
	if (!ret) {
		dev_info(dev, "RAW10 registered, %d lanes, %lld Hz link\n",
			 s->lanes, s->link);
		return 0;
	}
	v4l2_subdev_cleanup(&s->sd);
entity:
	media_entity_cleanup(&s->sd.entity);
controls:
	v4l2_ctrl_handler_free(&s->controls);
	return ret;
}

static void gb3_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct gb3_sensor *s = gb3_sensor(sd);

	v4l2_async_unregister_subdev(sd);
	mutex_lock(s->controls.lock);
	if (s->streaming)
		gb3_disable(sd, NULL, 0, 1);
	mutex_unlock(s->controls.lock);
	v4l2_subdev_cleanup(sd);
	media_entity_cleanup(&sd->entity);
	v4l2_ctrl_handler_free(&s->controls);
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
	.remove = gb3_remove,
};
module_i2c_driver(gb3_driver);

MODULE_DESCRIPTION("Samsung 960QFG OV02C10 RAW10 sensor driver");
MODULE_VERSION("0.3.1");
MODULE_LICENSE("GPL");
