#ifndef CARLINK_VEHICLE_TELEMETRY_H
#define CARLINK_VEHICLE_TELEMETRY_H

#include <stdbool.h>
#include <stdint.h>

#define CARLINK_MAX_DTC_CODES 8U
#define CARLINK_DTC_CODE_LEN  6U

#define CARLINK_TEMP_OVERHEAT_C   105
#define CARLINK_BATTERY_LOW_MV    11800U
#define CARLINK_OVERSPEED_KMH     120U
#define CARLINK_HIGH_RPM_LIMIT    6500U

typedef enum {
    CARLINK_ALERT_NONE           = 0U,
    CARLINK_ALERT_OVERHEAT       = 1U << 0,
    CARLINK_ALERT_LOW_BATTERY    = 1U << 1,
    CARLINK_ALERT_OVERSPEED      = 1U << 2,
    CARLINK_ALERT_HIGH_RPM       = 1U << 3,
    CARLINK_ALERT_CHECK_ENGINE   = 1U << 4
} carlink_alert_flag_t;

typedef struct {
    char code[CARLINK_DTC_CODE_LEN];
    bool confirmed;
} carlink_dtc_t;

typedef struct {
    uint32_t timestamp_ms;
    uint16_t engine_rpm;
    uint8_t vehicle_speed_kmh;
    int16_t coolant_temp_c;
    uint8_t throttle_pos_pct;
    uint8_t fuel_level_pct;
    uint16_t battery_mv;
    bool mil_active;
    uint8_t dtc_count;
    carlink_dtc_t dtc_codes[CARLINK_MAX_DTC_CODES];
    uint32_t alert_flags;
} carlink_telemetry_t;

void carlink_telemetry_init(carlink_telemetry_t *telemetry, uint32_t timestamp_ms);
uint32_t carlink_telemetry_evaluate_alerts(carlink_telemetry_t *telemetry);
bool carlink_telemetry_add_dtc(carlink_telemetry_t *telemetry, const char *code, bool confirmed);

#endif /* CARLINK_VEHICLE_TELEMETRY_H */
