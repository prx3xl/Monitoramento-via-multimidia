#include "carlink/bt_transport.h"

#include "carlink/vehicle_telemetry.h"

#include <cjson/cJSON.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint16_t carlink_bt_crc16_ccitt(const uint8_t *data, size_t len) {
    uint16_t crc = 0xFFFFU;

    if (data == NULL) {
        return 0U;
    }

    for (size_t i = 0U; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8U);
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            if ((crc & 0x8000U) != 0U) {
                crc = (uint16_t)((crc << 1U) ^ 0x1021U);
            } else {
                crc = (uint16_t)(crc << 1U);
            }
        }
    }

    return crc;
}

carlink_bt_status_t carlink_bt_serialize_telemetry_json(
    const carlink_telemetry_t *telemetry,
    char *out_json,
    size_t out_json_size,
    size_t *out_written
) {
    if (telemetry == NULL || out_json == NULL || out_json_size == 0U) {
        return CARLINK_BT_ERR_NULL_PTR;
    }

    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return CARLINK_BT_ERR_SERIALIZE;
    }

    cJSON_AddNumberToObject(root, "ts_ms", (double)telemetry->timestamp_ms);
    cJSON_AddNumberToObject(root, "rpm", (double)telemetry->engine_rpm);
    cJSON_AddNumberToObject(root, "speed_kmh", (double)telemetry->vehicle_speed_kmh);
    cJSON_AddNumberToObject(root, "coolant_c", (double)telemetry->coolant_temp_c);
    cJSON_AddNumberToObject(root, "throttle_pct", (double)telemetry->throttle_pos_pct);
    cJSON_AddNumberToObject(root, "fuel_pct", (double)telemetry->fuel_level_pct);
    cJSON_AddNumberToObject(root, "battery_mv", (double)telemetry->battery_mv);
    cJSON_AddBoolToObject(root, "mil", telemetry->mil_active ? 1 : 0);
    cJSON_AddNumberToObject(root, "alerts", (double)telemetry->alert_flags);

    cJSON *dtc_array = cJSON_AddArrayToObject(root, "dtc");
    if (dtc_array == NULL) {
        cJSON_Delete(root);
        return CARLINK_BT_ERR_SERIALIZE;
    }

    for (uint8_t i = 0U; i < telemetry->dtc_count; i++) {
        cJSON *entry = cJSON_CreateObject();
        if (entry == NULL) {
            cJSON_Delete(root);
            return CARLINK_BT_ERR_SERIALIZE;
        }
        cJSON_AddStringToObject(entry, "code", telemetry->dtc_codes[i].code);
        cJSON_AddBoolToObject(entry, "confirmed", telemetry->dtc_codes[i].confirmed ? 1 : 0);
        cJSON_AddItemToArray(dtc_array, entry);
    }

    char *rendered = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);

    if (rendered == NULL) {
        return CARLINK_BT_ERR_SERIALIZE;
    }

    const size_t rendered_len = strlen(rendered);
    if (rendered_len + 1U > out_json_size) {
        cJSON_free(rendered);
        return CARLINK_BT_ERR_BUFFER_TOO_SMALL;
    }

    (void)memcpy(out_json, rendered, rendered_len + 1U);
    if (out_written != NULL) {
        *out_written = rendered_len;
    }

    cJSON_free(rendered);
    return CARLINK_BT_OK;
}

carlink_bt_status_t carlink_bt_pack_frame(
    uint8_t sequence,
    const uint8_t *payload,
    size_t payload_len,
    uint8_t *out_packet,
    size_t out_packet_size,
    size_t *out_packet_len
) {
    if (payload == NULL || out_packet == NULL) {
        return CARLINK_BT_ERR_NULL_PTR;
    }
    if (payload_len == 0U || payload_len > CARLINK_BT_MAX_PAYLOAD_SIZE) {
        return CARLINK_BT_ERR_INVALID_FRAME;
    }

    const size_t required_size = CARLINK_BT_HEADER_SIZE + payload_len + CARLINK_BT_TRAILER_SIZE;
    if (out_packet_size < required_size) {
        return CARLINK_BT_ERR_BUFFER_TOO_SMALL;
    }

    out_packet[0] = CARLINK_BT_FRAME_STX;
    out_packet[1] = sequence;
    out_packet[2] = (uint8_t)((payload_len >> 8U) & 0xFFU);
    out_packet[3] = (uint8_t)(payload_len & 0xFFU);

    (void)memcpy(&out_packet[CARLINK_BT_HEADER_SIZE], payload, payload_len);

    const uint16_t crc = carlink_bt_crc16_ccitt(&out_packet[1], 3U + payload_len);
    const size_t trailer_offset = CARLINK_BT_HEADER_SIZE + payload_len;

    out_packet[trailer_offset] = (uint8_t)((crc >> 8U) & 0xFFU);
    out_packet[trailer_offset + 1U] = (uint8_t)(crc & 0xFFU);
    out_packet[trailer_offset + 2U] = CARLINK_BT_FRAME_ETX;

    if (out_packet_len != NULL) {
        *out_packet_len = required_size;
    }

    return CARLINK_BT_OK;
}

carlink_bt_status_t carlink_bt_unpack_frame(
    const uint8_t *packet,
    size_t packet_len,
    uint8_t *out_sequence,
    uint8_t *out_payload,
    size_t out_payload_size,
    size_t *out_payload_len
) {
    if (packet == NULL || out_payload == NULL) {
        return CARLINK_BT_ERR_NULL_PTR;
    }
    if (packet_len < (CARLINK_BT_HEADER_SIZE + CARLINK_BT_TRAILER_SIZE + 1U)) {
        return CARLINK_BT_ERR_INVALID_FRAME;
    }
    if (packet[0] != CARLINK_BT_FRAME_STX) {
        return CARLINK_BT_ERR_INVALID_FRAME;
    }

    const size_t payload_len = ((size_t)packet[2] << 8U) | (size_t)packet[3];
    const size_t expected_total = CARLINK_BT_HEADER_SIZE + payload_len + CARLINK_BT_TRAILER_SIZE;

    if (payload_len == 0U || payload_len > CARLINK_BT_MAX_PAYLOAD_SIZE ||
        packet_len != expected_total) {
        return CARLINK_BT_ERR_INVALID_FRAME;
    }

    const size_t trailer_offset = CARLINK_BT_HEADER_SIZE + payload_len;
    if (packet[trailer_offset + 2U] != CARLINK_BT_FRAME_ETX) {
        return CARLINK_BT_ERR_INVALID_FRAME;
    }

    const uint16_t expected_crc = carlink_bt_crc16_ccitt(&packet[1], 3U + payload_len);
    const uint16_t actual_crc =
        (uint16_t)(((uint16_t)packet[trailer_offset] << 8U) | (uint16_t)packet[trailer_offset + 1U]);

    if (expected_crc != actual_crc) {
        return CARLINK_BT_ERR_CRC_MISMATCH;
    }
    if (out_payload_size < payload_len) {
        return CARLINK_BT_ERR_BUFFER_TOO_SMALL;
    }

    (void)memcpy(out_payload, &packet[CARLINK_BT_HEADER_SIZE], payload_len);

    if (out_sequence != NULL) {
        *out_sequence = packet[1];
    }
    if (out_payload_len != NULL) {
        *out_payload_len = payload_len;
    }

    return CARLINK_BT_OK;
}

carlink_bt_status_t carlink_bt_send_telemetry(
    carlink_bt_channel_t *channel,
    const carlink_telemetry_t *telemetry
) {
    char json_buf[CARLINK_BT_MAX_PAYLOAD_SIZE] = {0};
    uint8_t packet_buf[CARLINK_BT_MAX_PACKET_SIZE] = {0};
    size_t json_len = 0U;
    size_t packet_len = 0U;

    if (channel == NULL || channel->write_cb == NULL || telemetry == NULL) {
        return CARLINK_BT_ERR_NULL_PTR;
    }

    carlink_bt_status_t status =
        carlink_bt_serialize_telemetry_json(telemetry, json_buf, sizeof(json_buf), &json_len);
    if (status != CARLINK_BT_OK) {
        return status;
    }

    status = carlink_bt_pack_frame(
        channel->sequence,
        (const uint8_t *)json_buf,
        json_len,
        packet_buf,
        sizeof(packet_buf),
        &packet_len
    );
    if (status != CARLINK_BT_OK) {
        return status;
    }

    if (channel->write_cb(packet_buf, packet_len, channel->ctx) < 0) {
        return CARLINK_BT_ERR_SERIALIZE;
    }

    channel->sequence++;
    return CARLINK_BT_OK;
}
