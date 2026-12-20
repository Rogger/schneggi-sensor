#include "app_zcl_report.h"

#include <stddef.h>
#include <string.h>

#include <zcl/zb_zcl_power_config.h>
#include <zcl/zb_zcl_temp_measurement_addons.h>
#include <zcl/zb_zcl_reporting.h>

#include "zcl/zb_zcl_concentration_measurement.h"

bool app_zcl_custom_s16_reporting_active(zb_uint8_t endpoint,
					 zb_uint16_t cluster_id,
					 zb_uint16_t attr_id)
{
	zb_zcl_reporting_info_t *info = zb_zcl_find_reporting_info_manuf(
		endpoint, cluster_id, ZB_ZCL_CLUSTER_SERVER_ROLE, attr_id,
		ZB_ZCL_NON_MANUFACTURER_SPECIFIC);

	/* ZBOSS keeps the peer endpoint when Configure Reporting restores defaults.
	 * Distinguish that state from a custom S16 reporting configuration so the
	 * firmware's legacy thresholds resume after a reset.
	 */
	return info != NULL &&
		info->direction == ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT &&
		info->dst.endpoint != 0U &&
		(info->u.send_info.min_interval != info->u.send_info.def_min_interval ||
		 info->u.send_info.max_interval != info->u.send_info.def_max_interval ||
		 info->u.send_info.delta.s16 != 0);
}

zb_zcl_status_t app_zcl_report_temperature(zb_uint8_t endpoint, int16_t centi_c)
{
	return zb_zcl_set_attr_val(endpoint,
				   ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
				   ZB_ZCL_CLUSTER_SERVER_ROLE,
				   ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID,
				   (zb_uint8_t *)&centi_c,
				   ZB_FALSE);
}

zb_zcl_status_t app_zcl_report_humidity(zb_uint8_t endpoint, uint16_t centi_percent)
{
	return zb_zcl_set_attr_val(endpoint,
				   ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT,
				   ZB_ZCL_CLUSTER_SERVER_ROLE,
				   ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID,
				   (zb_uint8_t *)&centi_percent,
				   ZB_FALSE);
}

static bool single_is_nan(float value)
{
	uint32_t bits;

	memcpy(&bits, &value, sizeof(bits));
	return (bits & 0x7F800000U) == 0x7F800000U && (bits & 0x007FFFFFU) != 0U;
}

zb_zcl_status_t app_zcl_report_co2_fraction(zb_uint8_t endpoint, float fraction)
{
	/* ZBOSS restores NVRAM reporting slots with reported_value = 0xFFFFFFFF
	 * (NaN for float). Without ZB_ZCL_REPORT_IS_FIRST, every delta check
	 * compares NaN >= delta (always false) and suppresses CO2 reports.
	 */
	zb_zcl_reporting_info_t *info = zb_zcl_find_reporting_info_manuf(
		endpoint, ZB_ZCL_CLUSTER_ID_CONCENTRATION_MEASUREMENT,
		ZB_ZCL_CLUSTER_SERVER_ROLE, ZB_ZCL_ATTR_CONCENTRATION_MEASUREMENT_VALUE_ID,
		ZB_ZCL_NON_MANUFACTURER_SPECIFIC);
	if (info != NULL &&
	    info->direction == ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT &&
	    single_is_nan(info->u.send_info.reported_value.single)) {
		ZB_ZCL_SET_REPORTING_FLAG(info, ZB_ZCL_REPORT_IS_FIRST);
	}

	return zb_zcl_set_attr_val(endpoint,
				   ZB_ZCL_CLUSTER_ID_CONCENTRATION_MEASUREMENT,
				   ZB_ZCL_CLUSTER_SERVER_ROLE,
				   ZB_ZCL_ATTR_CONCENTRATION_MEASUREMENT_VALUE_ID,
				   (zb_uint8_t *)&fraction,
				   ZB_FALSE);
}

static void mark_first_report(zb_uint8_t endpoint, zb_uint16_t cluster_id, zb_uint16_t attr_id)
{
	zb_zcl_reporting_info_t *info = zb_zcl_find_reporting_info_manuf(
		endpoint, cluster_id, ZB_ZCL_CLUSTER_SERVER_ROLE, attr_id,
		ZB_ZCL_NON_MANUFACTURER_SPECIFIC);
	if (info != NULL &&
	    info->direction == ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT) {
		ZB_ZCL_SET_REPORTING_FLAG(info, ZB_ZCL_REPORT_IS_FIRST);
	}
}

void app_zcl_mark_battery_first_report(zb_uint8_t endpoint)
{
	mark_first_report(endpoint, ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
			  ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID);
	mark_first_report(endpoint, ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
			  ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID);
}

zb_zcl_status_t app_zcl_report_battery_voltage(zb_uint8_t endpoint, uint8_t voltage_attribute)
{
	return zb_zcl_set_attr_val(endpoint,
				   ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
				   ZB_ZCL_CLUSTER_SERVER_ROLE,
				   ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID,
				   &voltage_attribute,
				   ZB_FALSE);
}

zb_zcl_status_t app_zcl_report_battery_percentage(zb_uint8_t endpoint, uint8_t percentage_attribute)
{
	return zb_zcl_set_attr_val(endpoint,
				   ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
				   ZB_ZCL_CLUSTER_SERVER_ROLE,
				   ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID,
				   &percentage_attribute,
				   ZB_FALSE);
}
