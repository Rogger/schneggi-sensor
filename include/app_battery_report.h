#ifndef APP_BATTERY_REPORT_H_
#define APP_BATTERY_REPORT_H_

#include <stdint.h>
#include <zboss_api.h>

/* Send a one-shot ZCL Report Attributes frame for PowerConfiguration
 * (battery_voltage + battery_percentage_remaining) directly to the coordinator
 * so a freshly inserted battery appears immediately without waiting for ZHA's
 * 1-hour minimum reporting interval. Must be called on the Zigbee thread.
 */
void app_battery_report_send_boot(zb_uint8_t endpoint,
				  uint8_t voltage_attribute,
				  uint8_t percentage_attribute);

/* Retry a failed boot battery report on subsequent joined sensor cycles.
 * No-op once delivered or while a frame is already in flight.
 */
void app_battery_report_retry_boot(void);

#ifdef UNIT_TEST
void app_battery_report_reset_state(void);
#endif

#endif /* APP_BATTERY_REPORT_H_ */
