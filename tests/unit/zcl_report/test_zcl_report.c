#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app_zcl_report.h"

#include <zcl/zb_zcl_power_config.h>
#include <zcl/zb_zcl_temp_measurement_addons.h>
#include <zcl/zb_zcl_reporting.h>

#include "zcl/zb_zcl_concentration_measurement.h"

struct zcl_set_attr_call {
	zb_uint8_t endpoint;
	zb_uint16_t cluster_id;
	zb_uint8_t cluster_role;
	zb_uint16_t attr_id;
	zb_bool_t check_access;
	uint8_t value[sizeof(float)];
	size_t value_size;
};

static struct zcl_set_attr_call last_call;
static zb_zcl_status_t next_status = ZB_ZCL_STATUS_SUCCESS;
static zb_zcl_reporting_info_t reporting_info;
static bool reporting_info_present;
static struct {
	zb_uint8_t endpoint;
	zb_uint16_t cluster_id;
	zb_uint8_t cluster_role;
	zb_uint16_t attr_id;
	zb_uint16_t manuf_code;
} reporting_lookup;

zb_zcl_reporting_info_t *zb_zcl_find_reporting_info_manuf(
	zb_uint8_t ep, zb_uint16_t cluster_id, zb_uint8_t cluster_role,
	zb_uint16_t attr_id, zb_uint16_t manuf_code)
{
	reporting_lookup.endpoint = ep;
	reporting_lookup.cluster_id = cluster_id;
	reporting_lookup.cluster_role = cluster_role;
	reporting_lookup.attr_id = attr_id;
	reporting_lookup.manuf_code = manuf_code;
	return reporting_info_present ? &reporting_info : NULL;
}

zb_zcl_status_t zb_zcl_set_attr_val(zb_uint8_t ep,
				    zb_uint16_t cluster_id,
				    zb_uint8_t cluster_role,
				    zb_uint16_t attr_id,
				    zb_uint8_t *value,
				    zb_bool_t check_access)
{
	last_call.endpoint = ep;
	last_call.cluster_id = cluster_id;
	last_call.cluster_role = cluster_role;
	last_call.attr_id = attr_id;
	last_call.check_access = check_access;

	if (cluster_id == ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT ||
	    cluster_id == ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT) {
		last_call.value_size = sizeof(int16_t);
	} else if (cluster_id == ZB_ZCL_CLUSTER_ID_CONCENTRATION_MEASUREMENT) {
		last_call.value_size = sizeof(float);
	} else {
		last_call.value_size = sizeof(uint8_t);
	}

	memcpy(last_call.value, value, last_call.value_size);
	return next_status;
}

static void reset_mock(zb_zcl_status_t status)
{
	memset(&last_call, 0, sizeof(last_call));
	next_status = status;
}

static void assert_common_mapping(zb_uint8_t endpoint,
				  zb_uint16_t cluster_id,
				  zb_uint16_t attr_id)
{
	assert(last_call.endpoint == endpoint);
	assert(last_call.cluster_id == cluster_id);
	assert(last_call.cluster_role == ZB_ZCL_CLUSTER_SERVER_ROLE);
	assert(last_call.attr_id == attr_id);
	assert(last_call.check_access == ZB_FALSE);
}

static void test_zcl_id_constants_match_spec_values(void)
{
	assert(ZB_ZCL_CLUSTER_ID_POWER_CONFIG == 0x0001U);
	assert(ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT == 0x0402U);
	assert(ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT == 0x0405U);
	assert(ZB_ZCL_CLUSTER_ID_CONCENTRATION_MEASUREMENT == 0x040DU);
	assert(ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID == 0x0000U);
	assert(ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID == 0x0000U);
	assert(ZB_ZCL_ATTR_CONCENTRATION_MEASUREMENT_VALUE_ID == 0x0000U);
	assert(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID == 0x0020U);
	assert(ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID == 0x0021U);
}

static int16_t captured_i16(void)
{
	int16_t value;

	memcpy(&value, last_call.value, sizeof(value));
	return value;
}

static uint16_t captured_u16(void)
{
	uint16_t value;

	memcpy(&value, last_call.value, sizeof(value));
	return value;
}

static float captured_float(void)
{
	float value;

	memcpy(&value, last_call.value, sizeof(value));
	return value;
}

static void test_temperature_mapping(void)
{
	const zb_uint8_t endpoint = 11U;
	const int16_t value = -1234;
	const zb_zcl_status_t status = 0x42U;

	reset_mock(status);

	assert(app_zcl_report_temperature(endpoint, value) == status);
	assert_common_mapping(endpoint,
			      ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
			      ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID);
	assert(last_call.value_size == sizeof(value));
	assert(captured_i16() == value);
}

static void test_humidity_mapping(void)
{
	const zb_uint8_t endpoint = 12U;
	const uint16_t value = 5678U;
	const zb_zcl_status_t status = 0x43U;

	reset_mock(status);

	assert(app_zcl_report_humidity(endpoint, value) == status);
	assert_common_mapping(endpoint,
			      ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT,
			      ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID);
	assert(last_call.value_size == sizeof(value));
	assert(captured_u16() == value);
}

static void test_co2_mapping(void)
{
	const zb_uint8_t endpoint = 13U;
	const float value = 0.00042f;
	const zb_zcl_status_t status = 0x44U;

	reset_mock(status);
	reporting_info_present = false;

	assert(app_zcl_report_co2_fraction(endpoint, value) == status);
	assert_common_mapping(endpoint,
			      ZB_ZCL_CLUSTER_ID_CONCENTRATION_MEASUREMENT,
			      ZB_ZCL_ATTR_CONCENTRATION_MEASUREMENT_VALUE_ID);
	assert(last_call.value_size == sizeof(value));
	assert(captured_float() == value);
}

static void test_co2_nan_reported_value_sets_first_report_flag(void)
{
	const zb_uint8_t endpoint = 1U;

	memset(&reporting_info, 0, sizeof(reporting_info));
	reporting_info_present = true;
	reporting_info.direction = ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT;
	/* ZBOSS initializes restored NVRAM reporting slots with 0xFFFFFFFF (NaN). */
	reporting_info.u.send_info.reported_value.u32 = 0xFFFFFFFFU;

	reset_mock(ZB_ZCL_STATUS_SUCCESS);
	assert(app_zcl_report_co2_fraction(endpoint, 0.0004f) == ZB_ZCL_STATUS_SUCCESS);
	assert((reporting_info.flags & ZB_ZCL_REPORT_IS_FIRST) != 0U);

	/* Once a real value has been reported, leave flags untouched. */
	reporting_info.flags = 0U;
	reporting_info.u.send_info.reported_value.single = 0.0004f;
	assert(app_zcl_report_co2_fraction(endpoint, 0.0014f) == ZB_ZCL_STATUS_SUCCESS);
	assert((reporting_info.flags & ZB_ZCL_REPORT_IS_FIRST) == 0U);
	reporting_info_present = false;
}

static void test_battery_voltage_mapping(void)
{
	const zb_uint8_t endpoint = 14U;
	const uint8_t value = 42U;
	const zb_zcl_status_t status = 0x45U;

	reset_mock(status);

	assert(app_zcl_report_battery_voltage(endpoint, value) == status);
	assert_common_mapping(endpoint,
			      ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
			      ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_VOLTAGE_ID);
	assert(last_call.value_size == sizeof(value));
	assert(last_call.value[0] == value);
}

static void test_battery_first_report_marks_both_attributes(void)
{
	const zb_uint8_t endpoint = 1U;

	memset(&reporting_info, 0, sizeof(reporting_info));
	reporting_info_present = true;
	reporting_info.direction = ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT;

	app_zcl_mark_battery_first_report(endpoint);
	assert((reporting_info.flags & ZB_ZCL_REPORT_IS_FIRST) != 0U);
	assert(reporting_lookup.endpoint == endpoint);
	assert(reporting_lookup.cluster_id == ZB_ZCL_CLUSTER_ID_POWER_CONFIG);
	assert(reporting_lookup.cluster_role == ZB_ZCL_CLUSTER_SERVER_ROLE);
	assert(reporting_lookup.attr_id == ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID);
	assert(reporting_lookup.manuf_code == ZB_ZCL_NON_MANUFACTURER_SPECIFIC);

	/* Ignore receive-reporting slots. */
	reporting_info.flags = 0U;
	reporting_info.direction = ZB_ZCL_CONFIGURE_REPORTING_RECV_REPORT;
	app_zcl_mark_battery_first_report(endpoint);
	assert((reporting_info.flags & ZB_ZCL_REPORT_IS_FIRST) == 0U);
	reporting_info_present = false;
}

static void test_battery_percentage_mapping(void)
{
	const zb_uint8_t endpoint = 15U;
	const uint8_t value = 198U;
	const zb_zcl_status_t status = 0x46U;

	reset_mock(status);

	assert(app_zcl_report_battery_percentage(endpoint, value) == status);
	assert_common_mapping(endpoint,
			      ZB_ZCL_CLUSTER_ID_POWER_CONFIG,
			      ZB_ZCL_ATTR_POWER_CONFIG_BATTERY_PERCENTAGE_REMAINING_ID);
	assert(last_call.value_size == sizeof(value));
	assert(last_call.value[0] == value);
}

static void test_custom_reporting_detection_and_reset(void)
{
	const zb_uint8_t endpoint = 1U;

	memset(&reporting_info, 0, sizeof(reporting_info));
	reporting_info.u.send_info.def_min_interval = 5U;
	reporting_info.u.send_info.min_interval = 5U;
	reporting_info_present = false;
	assert(!app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));

	reporting_info_present = true;
	reporting_info.dst.endpoint = 0U;
	reporting_info.u.send_info.delta.s16 = 1;
	assert(!app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));

	reporting_info.dst.endpoint = 2U;
	assert(app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT,
		ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID));
	assert(reporting_lookup.endpoint == endpoint);
	assert(reporting_lookup.cluster_id == ZB_ZCL_CLUSTER_ID_REL_HUMIDITY_MEASUREMENT);
	assert(reporting_lookup.cluster_role == ZB_ZCL_CLUSTER_SERVER_ROLE);
	assert(reporting_lookup.attr_id == ZB_ZCL_ATTR_REL_HUMIDITY_MEASUREMENT_VALUE_ID);
	assert(reporting_lookup.manuf_code == ZB_ZCL_NON_MANUFACTURER_SPECIFIC);

	reporting_info.u.send_info.delta.s16 = 0;
	reporting_info.u.send_info.min_interval = 30U;
	assert(app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));

	reporting_info.u.send_info.min_interval = 5U;
	reporting_info.u.send_info.max_interval = 3600U;
	assert(app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));
	reporting_info.direction = ZB_ZCL_CONFIGURE_REPORTING_RECV_REPORT;
	assert(!app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));
	reporting_info.direction = ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT;

	/* ZBOSS retains dst.endpoint after a peer restores default reporting. */
	reporting_info.u.send_info.max_interval = 0U;
	assert(!app_zcl_custom_s16_reporting_active(endpoint,
		ZB_ZCL_CLUSTER_ID_TEMP_MEASUREMENT,
		ZB_ZCL_ATTR_TEMP_MEASUREMENT_VALUE_ID));
}

int main(void)
{
	test_zcl_id_constants_match_spec_values();
	test_temperature_mapping();
	test_humidity_mapping();
	test_co2_mapping();
	test_co2_nan_reported_value_sets_first_report_flag();
	test_battery_voltage_mapping();
	test_battery_first_report_marks_both_attributes();
	test_battery_percentage_mapping();
	test_custom_reporting_detection_and_reset();

	printf("zcl_report unit tests passed\n");
	return 0;
}
