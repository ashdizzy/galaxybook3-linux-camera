// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../driver/gb3_clock.h"

typedef uint8_t u8;
typedef uint16_t u16;
struct device { int dummy; };
struct i2c_client { struct device dev; int adapter, addr; };
struct regulator_bulk_data { const char *supply; };
struct i2c_msg { int addr, flags, len; u8 *buf; };
static struct clk { unsigned long rate; } clock_source;
static struct gpio_desc { int dummy; } pin;
static int fail, transfers, id, disable_error, rails_on;
static char calls[64];
static int record(char c)
{
	size_t n = strlen(calls);
	assert(n + 1 < sizeof(calls));
	calls[n] = c;
	calls[n + 1] = 0;
	return fail == c ? -EIO : 0;
}

#define ARRAY_SIZE(a) ((int)(sizeof(a) / sizeof((a)[0])))
#define I2C_M_RD 1
#define dmi_match(...) true
#define i2c_check_functionality(...) true
#define devm_clk_get(...) (&clock_source)
#define clk_get_rate(c) ((c)->rate)
#define IS_ERR(p) (!(p))
#define PTR_ERR(p) (-EIO)
static int dev_err_probe(struct device *d, int e, const char *fmt, ...)
{
	assert(d && fmt);
	return e;
}
#define dev_info(...) ((void)0)
#define dev_err(...) ((void)0)
#define devm_gpiod_get_optional(...) (&pin)
#define regulator_bulk_get(d, n, r) ((void)(r), record('G'))
#define clk_prepare_enable(...) record('C')
#define regulator_bulk_enable(...) (rails_on = !record('E'), rails_on ? 0 : -EIO)
#define usleep_range(...) ((void)0)
#define gpiod_set_value_cansleep(p, v) record((v) ? 'R' : 'D')
#define clk_disable_unprepare(...) record('S')
#define regulator_bulk_free(...) record('F')
#define regulator_bulk_disable(...) mock_disable()
static int mock_disable(void)
{
	record('P');
	if (!disable_error)
		rails_on = 0;
	return disable_error;
}
static int i2c_transfer(int adapter, struct i2c_msg *msg, int count)
{
	assert(adapter == 1 && count == 2 && rails_on);
	assert(msg[0].addr == 0x36 && msg[1].addr == msg[0].addr);
	assert(msg[0].len == 2 && msg[0].buf[0] == 0x30 && msg[0].buf[1] == 0x0a);
	assert(msg[1].len == 2 && msg[1].flags == I2C_M_RD);
	record('I');
	msg[1].buf[0] = id >> 8;
	msg[1].buf[1] = id & 255;
	return transfers;
}
#include "probe.inc"

int main(void)
{
	struct i2c_client client = { .adapter = 1, .addr = 0x36 };
	const char *full = "GCEDIRPSF";
	clock_source.rate = 26000000;
	id = 0x5602;
	transfers = 2;
#define CHECK(err, trace) do { calls[0] = 0; assert(gb3_probe(&client) == (err)); \
	assert(!strcmp(calls, (trace))); assert(rails_on == !!disable_error); } while (0)
	fail = 'G'; CHECK(-EIO, "G");
	fail = 'C'; CHECK(-EIO, "GCF");
	fail = 'E'; CHECK(-EIO, "GCESF");
	fail = 0; CHECK(0, full);
	transfers = 1; CHECK(-EIO, full);
	transfers = -ENXIO; CHECK(-ENXIO, full);
	transfers = 2; id = 0; CHECK(-ENODEV, full);
	id = 0x5602; disable_error = -EBUSY; CHECK(-EBUSY, full);
	puts("8 simulated probe paths verified. Failed disable leaves mock supplies enabled.");
	return 0;
}
