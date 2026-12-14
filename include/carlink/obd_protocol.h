#ifndef CARLINK_OBD_PROTOCOL_H
#define CARLINK_OBD_PROTOCOL_H

#include "carlink/vehicle_telemetry.h"

#include <stddef.h>
#include <stdint.h>

#define CARLINK_OBD_MAX_PAYLOAD 8U

typedef enum {
    CARLINK_OBD_PID_COOLANT_TEMP  = 0x05U,
    CARLINK_OBD_PID_ENGINE_RPM    = 0x0CU,
    CARLINK_OBD_PID_VEHICLE_SPEED = 0x0DU,
    CARLINK_OBD_PID_THROTTLE_POS  = 0x11U,
    CARLINK_OBD_PID_FUEL_LEVEL    = 0x2FU,
    CARLINK_OBD_PID_BATTERY_VOLT  = 0x42U
} carlink_obd_pid_t;

typedef enum {
    CARLINK_OBD_OK = 0,
    CARLINK_OBD_ERR_NULL_PTR = -1,
    CARLINK_OBD_ERR_INVALID_LEN = -2,
    CARLINK_OBD_ERR_INVALID_MODE = -3,
    CARLINK_OBD_ERR_UNSUPPORTED_PID = -4
} carlink_obd_status_t;

typedef struct {
    uint8_t mode;
    uint8_t pid;
    uint8_t data[CARLINK_OBD_MAX_PAYLOAD];
    size_t data_len;
} carlink_obd_frame_t;

carlink_obd_status_t carlink_obd_parse_hex_frame(
    const char *raw_ascii,
    carlink_obd_frame_t *out_frame
);

carlink_obd_status_t carlink_obd_apply_frame(
    const carlink_obd_frame_t *frame,
    carlink_telemetry_t *telemetry
);

#endif /* CARLINK_OBD_PROTOCOL_H */
