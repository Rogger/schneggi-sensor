#ifndef ZB_ZCL_REPORTING_H_
#define ZB_ZCL_REPORTING_H_

#include <zboss_api.h>

#define ZB_ZCL_NON_MANUFACTURER_SPECIFIC ((zb_uint16_t)0xFFFFU)
#define ZB_ZCL_CONFIGURE_REPORTING_SEND_REPORT 0U
#define ZB_ZCL_CONFIGURE_REPORTING_RECV_REPORT 1U
#define ZB_ZCL_REPORT_IS_FIRST ((zb_uint8_t)(1U << 6))
#define ZB_ZCL_SET_REPORTING_FLAG(rep_info, f) ((rep_info)->flags |= (zb_uint8_t)(f))

typedef struct {
	zb_uint8_t direction;
	zb_uint8_t flags;
	struct {
		zb_uint8_t endpoint;
	} dst;
	union {
		struct {
			zb_uint16_t min_interval;
			zb_uint16_t max_interval;
			union {
				zb_int16_t s16;
			} delta;
			union {
				float single;
				uint32_t u32;
			} reported_value;
			zb_uint16_t def_min_interval;
			zb_uint16_t def_max_interval;
		} send_info;
	} u;
} zb_zcl_reporting_info_t;

zb_zcl_reporting_info_t *zb_zcl_find_reporting_info_manuf(
	zb_uint8_t ep, zb_uint16_t cluster_id, zb_uint8_t cluster_role,
	zb_uint16_t attr_id, zb_uint16_t manuf_code);

#endif /* ZB_ZCL_REPORTING_H_ */
