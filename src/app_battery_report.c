#include "app_battery_report.h"

#include <stddef.h>
#include <zephyr/logging/log.h>
#include <zcl/zb_zcl_power_config.h>

LOG_MODULE_REGISTER(app_battery_report, LOG_LEVEL_INF);

/* ZHA and other coordinators serve the Home Automation profile on endpoint 1. */
#define COORDINATOR_ENDPOINT 1U

/* All functions run on the Zigbee thread. */
static enum {
	BATTERY_BOOT_REPORT_UNSET,
	BATTERY_BOOT_REPORT_IDLE,
	BATTERY_BOOT_REPORT_PENDING,
	BATTERY_BOOT_REPORT_DONE,
} report_state;

static zb_uint8_t report_endpoint;
static uint8_t report_voltage;
static uint8_t report_percentage;

static void report_sent(zb_bufid_t bufid)
{
	const zb_zcl_command_send_status_t *sent =
		ZB_BUF_GET_PARAM(bufid, zb_zcl_command_send_status_t);

	if (sent->status == RET_OK) {
		LOG_INF("Reported boot battery state (voltage=%u, percentage=%u)",
			report_voltage, report_percentage);
		report_state = BATTERY_BOOT_REPORT_DONE;
	} else {
		LOG_WRN("Boot battery report not delivered (%d); will retry", sent->status);
		report_state = BATTERY_BOOT_REPORT_IDLE;
	}
	zb_buf_free(bufid);
}

static void send_report(zb_bufid_t bufid)
{
	zb_addr_u coordinator = { .addr_short = 0x0000U };
	zb_uint8_t *ptr = ZB_ZCL_START_PACKET(bufid);

	ZB_ZCL_CONSTRUCT_GENERAL_COMMAND_RESP_FRAME_CONTROL(ptr);
	ZB_ZCL_CONSTRUCT_COMMAND_HEADER(ptr, ZB_ZCL_GET_SEQ_NUM(), ZB_ZCL_CMD_REPORT_ATTRIB);

	*ptr++ = (zb_uint8_t)(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID & 0xFFU);
	*ptr++ = (zb_uint8_t)(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID >> 8);
	*ptr++ = ZB_ZCL_ATTR_TYPE_U8;
	*ptr++ = report_voltage;

	*ptr++ = (zb_uint8_t)(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID & 0xFFU);
	*ptr++ = (zb_uint8_t)(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID >> 8);
	*ptr++ = ZB_ZCL_ATTR_TYPE_U8;
	*ptr++ = report_percentage;

	/* The callback owns the buffer only if the frame was queued. */
	if (zb_zcl_finish_and_send_packet(bufid, ptr, &coordinator,
					  ZB_APS_ADDR_MODE_16_ENDP_PRESENT, COORDINATOR_ENDPOINT,
					  report_endpoint, ZB_AF_HA_PROFILE_ID,
					  ZB_ZCL_CLUSTER_ID_POWER_CONFIG, report_sent) != RET_OK) {
		zb_buf_free(bufid);
		report_state = BATTERY_BOOT_REPORT_IDLE;
	}
}

static void queue_report(void)
{
	if (report_state != BATTERY_BOOT_REPORT_IDLE || !ZB_JOINED()) {
		return;
	}
	report_state = BATTERY_BOOT_REPORT_PENDING;
	if (zb_buf_get_out_delayed(send_report) != RET_OK) {
		report_state = BATTERY_BOOT_REPORT_IDLE;
	}
}

void app_battery_report_send_boot(zb_uint8_t endpoint,
				  uint8_t voltage_attribute,
				  uint8_t percentage_attribute)
{
	if (report_state == BATTERY_BOOT_REPORT_DONE ||
	    report_state == BATTERY_BOOT_REPORT_PENDING) {
		return;
	}
	report_endpoint = endpoint;
	report_voltage = voltage_attribute;
	report_percentage = percentage_attribute;
	report_state = BATTERY_BOOT_REPORT_IDLE;
	queue_report();
}

void app_battery_report_retry_boot(void)
{
	queue_report();
}

#ifdef UNIT_TEST
void app_battery_report_reset_state(void)
{
	report_state = BATTERY_BOOT_REPORT_UNSET;
	report_endpoint = 0U;
	report_voltage = 0U;
	report_percentage = 0U;
}
#endif
