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
struct regulator { int index; };
static struct regulator supplies[] = { {0}, {1}, {2} };
struct regulator_bulk_data { const char *supply; struct regulator *consumer; };
struct i2c_msg { int addr, flags, len; u8 *buf; };
static struct clk { unsigned long rate; } clock_source;
static struct gpio_desc { int dummy; } pin;
static int fail, transfers, id, stuck, rails_on, reported, errors, tests;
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
#define dev_info(d, fmt, ...) do { if (strstr(fmt, "identified")) reported++; } while (0)
#define dev_err(...) ((void)errors++)
#define devm_gpiod_get_optional(...) (&pin)
static int regulator_bulk_get(struct device *d, int n, struct regulator_bulk_data *r)
{
	assert(d && n == 3);
	assert(!strcmp(r[0].supply, "dovdd"));
	assert(!strcmp(r[1].supply, "avdd"));
	assert(!strcmp(r[2].supply, "dvdd"));
	for (int i = 0; i < n; i++)
		r[i].consumer = &supplies[i];
	return record('G');
}
#define clk_prepare_enable(...) record('C')
static int regulator_enable(struct regulator *r)
{
	assert(!(rails_on & (1 << r->index)));
	if (record('a' + r->index))
		return -EIO;
	rails_on |= 1 << r->index;
	return 0;
}
#define usleep_range(...) ((void)0)
#define gpiod_set_value_cansleep(p, v) record((v) ? 'R' : 'D')
#define clk_disable_unprepare(...) record('S')
#define regulator_bulk_free(...) record('F')
static int regulator_disable(struct regulator *r)
{
	int bit = 1 << r->index;
	assert(rails_on & bit);
	record('x' + r->index);
	if (stuck & bit)
		return -EBUSY;
	rails_on &= ~bit;
	return 0;
}
static int i2c_transfer(int adapter, struct i2c_msg *msg, int count)
{
	assert(adapter == 1 && count == 2 && rails_on == 7);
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
	const char *full = "GCabcDIRzyxSF";
	clock_source.rate = 26000000;
	id = 0x5602;
	transfers = 2;
#define CHECK(err, trace) do { calls[0] = 0; rails_on = reported = errors = 0; \
	assert(gb3_probe(&client) == (err)); assert(!strcmp(calls, (trace))); \
	assert(rails_on == stuck && errors == __builtin_popcount(stuck)); \
	assert(reported == ((err) == 0)); tests++; } while (0)
	fail = 'G'; CHECK(-EIO, "G");
	fail = 'C'; CHECK(-EIO, "GCF");
	fail = 'a'; CHECK(-EIO, "GCaSF");
	fail = 'b'; CHECK(-EIO, "GCabxSF");
	fail = 'c'; CHECK(-EIO, "GCabcyxSF");
	stuck = 2; CHECK(-EIO, "GCabcyxSF");
	stuck = 0;
	fail = 0; CHECK(0, full);
	transfers = 1; CHECK(-EIO, full);
	transfers = -ENXIO; CHECK(-ENXIO, full);
	transfers = 2; id = 0; CHECK(-ENODEV, full);
	stuck = 5; CHECK(-ENODEV, full);
	id = 0x5602;
	for (stuck = 1; stuck <= 7; stuck++)
		CHECK(-EBUSY, full);
	stuck = 0;
	clock_source.rate = 19200000; CHECK(0, full);
	clock_source.rate = 24000000; CHECK(-EINVAL, "");
	printf("PASS %d simulated probe paths\n", tests);
	return 0;
}
