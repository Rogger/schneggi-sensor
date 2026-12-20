#include <assert.h>
#include <string.h>

#include "app_battery_report.h"
#include <zcl/zb_zcl_power_config.h>

uint8_t test_buffer[64];
zb_zcl_command_send_status_t test_send_status;
zb_uint8_t test_seq;
static bool joined, alloc_ok, send_ok;
static zb_callback_t buffer_cb, sent_cb;
static unsigned int allocs, frees, sends;
static size_t frame_length;
static zb_uint16_t dst_short;
static zb_uint8_t dst_mode, dst_ep, src_ep;
static zb_uint16_t profile, cluster;

bool test_joined(void) { return joined; }
zb_ret_t zb_buf_get_out_delayed(zb_callback_t cb)
{
	allocs++;
	if (!alloc_ok) {
		return RET_ERROR;
	}
	buffer_cb = cb;
	return RET_OK;
}
void zb_buf_free(zb_bufid_t buf)
{
	(void)buf;
	frees++;
}
zb_ret_t zb_zcl_finish_and_send_packet(zb_bufid_t buffer, zb_uint8_t *ptr,
				       const zb_addr_u *dst_addr, zb_uint8_t dst_addr_mode,
				       zb_uint8_t dst_endpoint, zb_uint8_t ep,
				       zb_uint16_t prof_id, zb_uint16_t cluster_id,
				       zb_callback_t cb)
{
	(void)buffer;
	sends++;
	frame_length = (size_t)(ptr - test_buffer);
	dst_short = dst_addr->addr_short;
	dst_mode = dst_addr_mode;
	dst_ep = dst_endpoint;
	src_ep = ep;
	profile = prof_id;
	cluster = cluster_id;
	sent_cb = cb;
	return send_ok ? RET_OK : RET_ERROR;
}

static void reset(void)
{
	joined = alloc_ok = send_ok = true;
	buffer_cb = sent_cb = NULL;
	allocs = frees = sends = 0;
	test_seq = 7;
	memset(test_buffer, 0, sizeof(test_buffer));
	app_battery_report_reset_state();
}

static void deliver(zb_ret_t status)
{
	zb_callback_t cb = buffer_cb;

	assert(cb != NULL);
	buffer_cb = NULL;
	cb(3);
	if (sends > 0 && send_ok) {
		test_send_status.status = status;
		sent_cb(3);
	}
}

static void test_boot_report_wire_format_and_single_delivery(void)
{
	const uint8_t expected[] = {
		0x18, 7, 0x0a,
		0x20, 0x00, 0x20, 42,
		0x21, 0x00, 0x20, 200,
	};

	reset();
	/* Retry before any boot report is configured is a no-op. */
	app_battery_report_retry_boot();
	assert(allocs == 0);

	app_battery_report_send_boot(1, 42, 200);
	assert(allocs == 1);
	/* No second buffer while the first report is in flight. */
	app_battery_report_retry_boot();
	app_battery_report_send_boot(1, 41, 190);
	assert(allocs == 1);

	deliver(RET_OK);
	assert(sends == 1 && frees == 1);
	assert(frame_length == sizeof(expected));
	assert(memcmp(test_buffer, expected, sizeof(expected)) == 0);
	assert(dst_short == 0x0000U && dst_mode == ZB_APS_ADDR_MODE_16_ENDP_PRESENT);
	assert(dst_ep == 1 && src_ep == 1);
	assert(profile == ZB_AF_HA_PROFILE_ID && cluster == ZB_ZCL_CLUSTER_ID_POWER_CONFIG);

	/* Once delivered, neither retry nor send triggers another frame. */
	app_battery_report_retry_boot();
	app_battery_report_send_boot(1, 40, 180);
	assert(allocs == 1 && sends == 1);
}

static void test_waits_until_joined(void)
{
	reset();
	joined = false;
	app_battery_report_send_boot(1, 42, 200);
	assert(allocs == 0);
	joined = true;
	app_battery_report_retry_boot();
	assert(allocs == 1);
}

static void test_failures_retry_until_delivered(void)
{
	reset();
	alloc_ok = false;
	app_battery_report_send_boot(1, 41, 195);
	alloc_ok = true;
	app_battery_report_retry_boot();
	assert(allocs == 2);

	/* A frame that could not be queued frees its buffer and retries. */
	send_ok = false;
	deliver(RET_OK);
	assert(sends == 1 && frees == 1);
	send_ok = true;
	app_battery_report_retry_boot();
	assert(allocs == 3);

	/* An undelivered frame retries cleanly until RET_OK. */
	deliver(RET_ERROR);
	assert(sends == 2 && frees == 2);
	app_battery_report_retry_boot();
	assert(allocs == 4);
	deliver(RET_OK);
	app_battery_report_retry_boot();
	assert(allocs == 4 && sends == 3);
}

int main(void)
{
	test_boot_report_wire_format_and_single_delivery();
	test_waits_until_joined();
	test_failures_retry_until_delivered();
	return 0;
}
