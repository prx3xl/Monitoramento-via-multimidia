#include "carlink/vehicle_telemetry.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void carlink_telemetry_init(carlink_telemetry_t *telemetry, uint32_t timestamp_ms) {
    if (telemetry == NULL) {
        return;
    }

    (void)memset(telemetry, 0, sizeof(*telemetry));
    telemetry->timestamp_ms = timestamp_ms;
}

uint32_t carlink_telemetry_evaluate_alerts(carlink_telemetry_t *telemetry) {
    uint32_t flags = CARLINK_ALERT_NONE;

    if (telemetry == NULL) {
        return CARLINK_ALERT_NONE;
    }

    if (telemetry->coolant_temp_c >= CARLINK_TEMP_OVERHEAT_C) {
        flags |= CARLINK_ALERT_OVERHEAT;
    }
    if (telemetry->battery_mv > 0U && telemetry->battery_mv < CARLINK_BATTERY_LOW_MV) {
        flags |= CARLINK_ALERT_LOW_BATTERY;
    }
    if (telemetry->vehicle_speed_kmh >= CARLINK_OVERSPEED_KMH) {
        flags |= CARLINK_ALERT_OVERSPEED;
    }
    if (telemetry->engine_rpm >= CARLINK_HIGH_RPM_LIMIT) {
        flags |= CARLINK_ALERT_HIGH_RPM;
    }
    if (telemetry->mil_active || telemetry->dtc_count > 0U) {
        flags |= CARLINK_ALERT_CHECK_ENGINE;
    }

    telemetry->alert_flags = flags;
    return flags;
}

bool carlink_telemetry_add_dtc(
    carlink_telemetry_t *telemetry,
    const char *code,
    bool confirmed
) {
    if (telemetry == NULL || code == NULL) {
        return false;
    }
    if (telemetry->dtc_count >= CARLINK_MAX_DTC_CODES) {
        return false;
    }

    const size_t code_len = strlen(code);
    if (code_len == 0U || code_len >= CARLINK_DTC_CODE_LEN) {
        return false;
    }

    carlink_dtc_t *slot = &telemetry->dtc_codes[telemetry->dtc_count];
    (void)snprintf(slot->code, sizeof(slot->code), "%s", code);
    slot->confirmed = confirmed;
    telemetry->dtc_count++;
    telemetry->mil_active = telemetry->mil_active || confirmed;

    return true;
}
