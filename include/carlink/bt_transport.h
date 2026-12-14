#ifndef CARLINK_BT_TRANSPORT_H
#define CARLINK_BT_TRANSPORT_H

#include "carlink/vehicle_telemetry.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CARLINK_BT_FRAME_STX        0xAAU
#define CARLINK_BT_FRAME_ETX        0x55U
#define CARLINK_BT_HEADER_SIZE      4U
#define CARLINK_BT_TRAILER_SIZE     3U
#define CARLINK_BT_MAX_PAYLOAD_SIZE 512U
#define CARLINK_BT_MAX_PACKET_SIZE                                                                 \
    (CARLINK_BT_HEADER_SIZE + CARLINK_BT_MAX_PAYLOAD_SIZE + CARLINK_BT_TRAILER_SIZE)

typedef enum {
    CARLINK_BT_OK = 0,
    CARLINK_BT_ERR_NULL_PTR = -1,
    CARLINK_BT_ERR_BUFFER_TOO_SMALL = -2,
    CARLINK_BT_ERR_INVALID_FRAME = -3,
    CARLINK_BT_ERR_CRC_MISMATCH = -4,
    CARLINK_BT_ERR_SERIALIZE = -5
} carlink_bt_status_t;

/* Callback HAL para envio via socket Bluetooth RFCOMM/BLE ou UART */
typedef int (*carlink_bt_write_fn)(const uint8_t *data, size_t len, void *ctx);

typedef struct {
    carlink_bt_write_fn write_cb;
    void *ctx;
    uint8_t sequence;
} carlink_bt_channel_t;

uint16_t carlink_bt_crc16_ccitt(const uint8_t *data, size_t len);

carlink_bt_status_t carlink_bt_serialize_telemetry_json(
    const carlink_telemetry_t *telemetry,
    char *out_json,
    size_t out_json_size,
    size_t *out_written
);

carlink_bt_status_t carlink_bt_pack_frame(
    uint8_t sequence,
    const uint8_t *payload,
    size_t payload_len,
    uint8_t *out_packet,
    size_t out_packet_size,
    size_t *out_packet_len
);

carlink_bt_status_t carlink_bt_unpack_frame(
    const uint8_t *packet,
    size_t packet_len,
    uint8_t *out_sequence,
    uint8_t *out_payload,
    size_t out_payload_size,
    size_t *out_payload_len
);

carlink_bt_status_t carlink_bt_send_telemetry(
    carlink_bt_channel_t *channel,
    const carlink_telemetry_t *telemetry
);

#endif /* CARLINK_BT_TRANSPORT_H */
