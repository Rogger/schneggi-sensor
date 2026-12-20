#include "app_measurement_logic.h"

#include <limits.h>

struct battery_level_point {
	uint16_t lvl_pptt;
	uint16_t lvl_mv;
};

static const struct battery_level_point lipo_discharge_curve[] = {
	{10000, 4150},
	{9500, 4110},
	{9000, 4070},
	{8500, 4030},
	{8000, 4000},
	{7500, 3980},
	{7000, 3950},
	{6500, 3910},
	{6000, 3870},
	{5500, 3850},
	{5000, 3840},
	{4500, 3820},
	{4000, 3800},
	{3500, 3790},
	{3000, 3770},
	{2500, 3750},
	{2000, 3730},
	{1500, 3710},
	{1000, 3690},
	{500, 3610},
	{0, 3300},
};

#define APP_BATTERY_DIVIDER_HIGH_OHM 1500000
#define APP_BATTERY_DIVIDER_LOW_OHM 180000

static uint16_t abs_diff_s16(int16_t left, int16_t right)
{
	return left >= right ? (uint16_t)(left - right) : (uint16_t)(right - left);
}

bool app_should_sample_sensors(bool joined, bool has_initial_sample)
{
	return joined || !has_initial_sample;
}

bool app_report_due_s16(bool valid,
			int16_t previous_value,
			uint32_t previous_cycle,
			int16_t new_value,
			int16_t threshold,
			uint32_t current_cycle,
			uint32_t refresh_cycles)
{
	if (!valid) {
		return true;
	}

	if (abs_diff_s16(new_value, previous_value) >= (uint16_t)threshold) {
		return true;
	}

	return (current_cycle - previous_cycle) >= refresh_cycles;
}

unsigned int app_battery_level_pptt(unsigned int batt_mv)
{
	const struct battery_level_point *pb = lipo_discharge_curve;

	if (batt_mv >= pb->lvl_mv) {
		return pb->lvl_pptt;
	}

	while ((pb->lvl_pptt > 0U) && (batt_mv < pb->lvl_mv)) {
		++pb;
	}

	if (batt_mv < pb->lvl_mv) {
		return pb->lvl_pptt;
	}

	const struct battery_level_point *pa = pb - 1;

	return pb->lvl_pptt +
	       ((pa->lvl_pptt - pb->lvl_pptt) * (batt_mv - pb->lvl_mv) /
		(pa->lvl_mv - pb->lvl_mv));
}

static int32_t scale_battery_millivolts(int32_t adc_units, int64_t unit_scale)
{
	int64_t denom = (int64_t)APP_BATTERY_DIVIDER_LOW_OHM * unit_scale;
	int64_t num = (int64_t)adc_units *
		(APP_BATTERY_DIVIDER_HIGH_OHM + APP_BATTERY_DIVIDER_LOW_OHM);
	int64_t battery_mv =
		num >= 0 ? (num + denom / 2) / denom : (num - denom / 2) / denom;

	if (battery_mv > INT32_MAX) {
		return INT32_MAX;
	}

	if (battery_mv < INT32_MIN) {
		return INT32_MIN;
	}

	return (int32_t)battery_mv;
}

int32_t app_battery_millivolts_from_adc(int32_t adc_mv)
{
	return scale_battery_millivolts(adc_mv, 1);
}

int32_t app_battery_millivolts_from_adc_10uv(int32_t adc_10uv)
{
	return scale_battery_millivolts(adc_10uv, APP_BATTERY_ADC_SCALE);
}

uint8_t app_battery_voltage_zcl_attribute(int32_t battery_mv)
{
	if (battery_mv <= 0) {
		return 0U;
	}

	int64_t rounded = ((int64_t)battery_mv + 50) / 100;
	if (rounded > UINT8_MAX) {
		return UINT8_MAX;
	}

	return (uint8_t)rounded;
}

uint8_t app_battery_percentage_from_mv(uint32_t battery_mv)
{
	return (uint8_t)((app_battery_level_pptt(battery_mv) + 50U) / 100U);
}

uint8_t app_battery_percentage_zcl_attribute(uint8_t percentage)
{
	if (percentage > 100U) {
		return 200U;
	}

	return (uint8_t)(percentage * 2U);
}

uint8_t app_battery_percentage_zcl_from_mv(uint32_t battery_mv)
{
	unsigned int half_percent = (app_battery_level_pptt(battery_mv) + 25U) / 50U;

	return half_percent > 200U ? 200U : (uint8_t)half_percent;
}
