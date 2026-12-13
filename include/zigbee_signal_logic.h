#ifndef ZIGBEE_SIGNAL_LOGIC_H_
#define ZIGBEE_SIGNAL_LOGIC_H_

#include <stdbool.h>
#include <stdint.h>

#if defined(CONFIG_ZIGBEE_LONG_POLL_INTERVAL_MS)
#define APP_ZIGBEE_LONG_POLL_INTERVAL_MS ((uint32_t)CONFIG_ZIGBEE_LONG_POLL_INTERVAL_MS)
#else
#define APP_ZIGBEE_LONG_POLL_INTERVAL_MS (120000U)
#endif

/* Keep sleepy end devices polling quickly after join/rejoin/reboot so the
 * coordinator can complete interviews, bindings, and Configure Reporting
 * before the device switches to its long poll interval.
 */
#define APP_ZIGBEE_JOIN_FAST_POLL_INTERVAL_MS (1000U)
#define APP_ZIGBEE_JOIN_FAST_POLL_DURATION_MS (90000U)

enum app_zigbee_signal {
	APP_ZIGBEE_SIGNAL_SKIP_STARTUP,
	APP_ZIGBEE_SIGNAL_DEVICE_FIRST_START,
	APP_ZIGBEE_SIGNAL_DEVICE_REBOOT,
	APP_ZIGBEE_SIGNAL_TC_REJOIN_DONE,
	APP_ZIGBEE_SIGNAL_STEERING,
	APP_ZIGBEE_SIGNAL_LEAVE,
	APP_ZIGBEE_SIGNAL_CAN_SLEEP,
	APP_ZIGBEE_SIGNAL_NLME_STATUS_INDICATION,
	APP_ZIGBEE_SIGNAL_OTHER,
};

enum app_commissioning_mode {
	APP_COMMISSIONING_NONE,
	APP_COMMISSIONING_INITIALIZATION,
};

struct app_zigbee_state {
	bool stack_initialised;
};

struct app_zigbee_actions {
	enum app_commissioning_mode commissioning_mode;
	bool schedule_sensor_loop;
	uint32_t schedule_sensor_loop_delay_ms;
	bool set_long_poll_interval;
	uint32_t long_poll_interval_ms;
	bool start_rejoin;
	bool stop_rejoin;
	bool restore_receiver;
	bool request_sleep;
	bool restart;
};

void app_zigbee_actions_reset(struct app_zigbee_actions *actions);

void app_zigbee_handle_signal(struct app_zigbee_state *state,
			      enum app_zigbee_signal signal,
			      bool status_ok,
			      bool parent_link_failure,
			      struct app_zigbee_actions *actions);

#endif /* ZIGBEE_SIGNAL_LOGIC_H_ */
