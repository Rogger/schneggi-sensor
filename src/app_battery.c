#include "app_battery.h"
#include "app_battery_report.h"
#include "app_measurement_logic.h"
#include "app_zcl_report.h"

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(app_battery, LOG_LEVEL_INF);

static int sample_millivolts(const struct app_battery *battery, int32_t *millivolts)
{
	/* nRF52840 SAADC writes signed 16-bit samples even in single-ended mode. */
	int16_t raw;
	struct adc_sequence sequence = {
		.buffer = &raw,
		.buffer_size = sizeof(raw),
		.calibrate = true,
	};
	int32_t value;
	int cleanup_err;
	int err = gpio_pin_set_dt(battery->enable, 1);

	if (err < 0) {
		goto disable;
	}
	k_sleep(K_MSEC(1));
	err = adc_sequence_init_dt(battery->adc, &sequence);
	if (err < 0) {
		goto disable;
	}
	err = adc_read(battery->adc->dev, &sequence);
	if (err < 0) {
		goto disable;
	}
	if (raw < 0) {
		err = -ERANGE;
		goto disable;
	}
	/* Scale before adc_raw_to_millivolts_dt() so integer truncation happens at
	 * 10 uV instead of 1 mV (which would lose ~9.3 mV across the divider).
	 */
	value = (int32_t)raw * APP_BATTERY_ADC_SCALE;
	err = adc_raw_to_millivolts_dt(battery->adc, &value);
	if (err < 0) {
		goto disable;
	}
	if (value < 0) {
		err = -ERANGE;
		goto disable;
	}
	*millivolts = app_battery_millivolts_from_adc_10uv(value);

disable:
	/* Always attempt to turn off the divider, including after an enable error.
	 * Preserve the original failure if cleanup also fails.
	 */
	cleanup_err = gpio_pin_set_dt(battery->enable, 0);
	if (cleanup_err < 0) {
		LOG_ERR("Could not disable battery monitor (%d)", cleanup_err);
		if (err == 0) {
			err = cleanup_err;
		}
	}
	return err;
}

int app_battery_update(struct app_battery *battery, uint8_t endpoint,
		       uint32_t cycle, uint32_t interval_cycles, bool joined)
{
	if (battery->reported && cycle - battery->reported_cycle < interval_cycles) {
		if (joined) {
			app_battery_report_retry_boot();
		}
		return 0;
	}

	int32_t millivolts = 0;
	int err = sample_millivolts(battery, &millivolts);
	if (err < 0) {
		LOG_WRN("Battery measurement failed (%d); retrying next sensor cycle", err);
		return err;
	}

	uint8_t voltage_zcl = app_battery_voltage_zcl_attribute(millivolts);
	uint8_t percentage_zcl = app_battery_percentage_zcl_from_mv((uint32_t)millivolts);
	LOG_INF("Battery: %d mV, %u.%u%%", millivolts,
		percentage_zcl / 2U, (percentage_zcl % 2U) * 5U);
	if (joined && !battery->reported) {
		app_zcl_mark_battery_first_report(endpoint);
	}
	zb_zcl_status_t voltage_status = app_zcl_report_battery_voltage(endpoint, voltage_zcl);
	zb_zcl_status_t percentage_status = app_zcl_report_battery_percentage(
		endpoint, percentage_zcl);
	if (voltage_status != ZB_ZCL_STATUS_SUCCESS || percentage_status != ZB_ZCL_STATUS_SUCCESS) {
		LOG_WRN("Battery attribute update failed (voltage=%u, percentage=%u)",
			voltage_status, percentage_status);
		return -EIO;
	}

	if (joined) {
		if (!battery->reported) {
			app_battery_report_send_boot(endpoint, voltage_zcl, percentage_zcl);
		}
		battery->reported = true;
		battery->reported_cycle = cycle;
	}
	return 0;
}
