#include "carlink/bt_transport.h"
#include "carlink/obd_protocol.h"
#include "carlink/vehicle_telemetry.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static int mock_bluetooth_rfcomm_write(const uint8_t *data, size_t len, void *ctx) {
    (void)ctx;

    if (data == NULL || len == 0U) {
        return -1;
    }

    uint8_t seq = 0U;
    uint8_t payload[CARLINK_BT_MAX_PAYLOAD_SIZE + 1U] = {0};
    size_t payload_len = 0U;

    const carlink_bt_status_t status =
        carlink_bt_unpack_frame(data, len, &seq, payload, CARLINK_BT_MAX_PAYLOAD_SIZE, &payload_len);
    if (status != CARLINK_BT_OK) {
        (void)fprintf(stderr, "Falha ao validar pacote Bluetooth (status=%d)\n", (int)status);
        return -1;
    }

    payload[payload_len] = '\0';
    (void)printf("[BT SPP TX seq=%u bytes=%zu] %s\n", (unsigned int)seq, len, (const char *)payload);
    return 0;
}

int main(void) {
    const char *sample_obd_frames[] = {
        "41 0C 1A F8", /* RPM = (0x1A*256 + 0xF8)/4 = 1726 */
        "41 0D 58",    /* Velocidade = 88 km/h */
        "41 05 8C",    /* Temperatura = 140 - 40 = 100 C */
        "41 11 40",    /* Borboleta = 25% */
        "41 2F 99",    /* Combustivel = 60% */
        "41 42 35 E8"  /* Bateria = 13800 mV (13.8V) */
    };

    carlink_telemetry_t telemetry;
    carlink_telemetry_init(&telemetry, 1700000000U);

    const size_t frame_count = sizeof(sample_obd_frames) / sizeof(sample_obd_frames[0]);
    for (size_t i = 0U; i < frame_count; i++) {
        carlink_obd_frame_t frame;
        if (carlink_obd_parse_hex_frame(sample_obd_frames[i], &frame) == CARLINK_OBD_OK) {
            (void)carlink_obd_apply_frame(&frame, &telemetry);
        }
    }

    (void)carlink_telemetry_add_dtc(&telemetry, "P0115", false);
    (void)carlink_telemetry_evaluate_alerts(&telemetry);

    carlink_bt_channel_t bt_channel = {
        .write_cb = mock_bluetooth_rfcomm_write,
        .ctx = NULL,
        .sequence = 1U,
    };

    if (carlink_bt_send_telemetry(&bt_channel, &telemetry) != CARLINK_BT_OK) {
        (void)fprintf(stderr, "Erro ao transmitir telemetria para multimidia Android.\n");
        return 1;
    }

    return 0;
}
