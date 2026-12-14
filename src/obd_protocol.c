#include "carlink/obd_protocol.h"

#include "carlink/vehicle_telemetry.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static int hex_nibble(char ch) {
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    const char upper = (char)toupper((unsigned char)ch);
    if (upper >= 'A' && upper <= 'F') {
        return 10 + (upper - 'A');
    }
    return -1;
}

carlink_obd_status_t carlink_obd_parse_hex_frame(
    const char *raw_ascii,
    carlink_obd_frame_t *out_frame
) {
    uint8_t bytes[2U + CARLINK_OBD_MAX_PAYLOAD] = {0};
    size_t byte_count = 0U;
    size_t idx = 0U;

    if (raw_ascii == NULL || out_frame == NULL) {
        return CARLINK_OBD_ERR_NULL_PTR;
    }

    while (raw_ascii[idx] != '\0') {
        while (raw_ascii[idx] != '\0' && isspace((unsigned char)raw_ascii[idx]) != 0) {
            idx++;
        }
        if (raw_ascii[idx] == '\0') {
            break;
        }
        if (raw_ascii[idx + 1U] == '\0') {
            return CARLINK_OBD_ERR_INVALID_LEN;
        }

        const int hi = hex_nibble(raw_ascii[idx]);
        const int lo = hex_nibble(raw_ascii[idx + 1U]);
        if (hi < 0 || lo < 0) {
            return CARLINK_OBD_ERR_INVALID_LEN;
        }

        if (byte_count >= sizeof(bytes)) {
            return CARLINK_OBD_ERR_INVALID_LEN;
        }

        bytes[byte_count] = (uint8_t)(((unsigned int)hi << 4U) | (unsigned int)lo);
        byte_count++;
        idx += 2U;
    }

    if (byte_count < 3U) {
        return CARLINK_OBD_ERR_INVALID_LEN;
    }

    /* Respostas OBD-II Modo 01 retornam 0x41 no primeiro byte */
    if (bytes[0] != 0x41U) {
        return CARLINK_OBD_ERR_INVALID_MODE;
    }

    out_frame->mode = bytes[0];
    out_frame->pid = bytes[1];
    out_frame->data_len = byte_count - 2U;

    for (size_t i = 0U; i < out_frame->data_len; i++) {
        out_frame->data[i] = bytes[i + 2U];
    }

    return CARLINK_OBD_OK;
}

carlink_obd_status_t carlink_obd_apply_frame(
    const carlink_obd_frame_t *frame,
    carlink_telemetry_t *telemetry
) {
    if (frame == NULL || telemetry == NULL) {
        return CARLINK_OBD_ERR_NULL_PTR;
    }
    if (frame->mode != 0x41U) {
        return CARLINK_OBD_ERR_INVALID_MODE;
    }

    switch (frame->pid) {
        case CARLINK_OBD_PID_COOLANT_TEMP:
            if (frame->data_len < 1U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->coolant_temp_c = (int16_t)((int)frame->data[0] - 40);
            break;

        case CARLINK_OBD_PID_ENGINE_RPM:
            if (frame->data_len < 2U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->engine_rpm =
                (uint16_t)((((uint32_t)frame->data[0] * 256U) + (uint32_t)frame->data[1]) / 4U);
            break;

        case CARLINK_OBD_PID_VEHICLE_SPEED:
            if (frame->data_len < 1U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->vehicle_speed_kmh = frame->data[0];
            break;

        case CARLINK_OBD_PID_THROTTLE_POS:
            if (frame->data_len < 1U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->throttle_pos_pct = (uint8_t)(((uint32_t)frame->data[0] * 100U) / 255U);
            break;

        case CARLINK_OBD_PID_FUEL_LEVEL:
            if (frame->data_len < 1U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->fuel_level_pct = (uint8_t)(((uint32_t)frame->data[0] * 100U) / 255U);
            break;

        case CARLINK_OBD_PID_BATTERY_VOLT:
            if (frame->data_len < 2U) {
                return CARLINK_OBD_ERR_INVALID_LEN;
            }
            telemetry->battery_mv =
                (uint16_t)(((uint32_t)frame->data[0] * 256U) + (uint32_t)frame->data[1]);
            break;

        default:
            return CARLINK_OBD_ERR_UNSUPPORTED_PID;
    }

    (void)carlink_telemetry_evaluate_alerts(telemetry);
    return CARLINK_OBD_OK;
}
