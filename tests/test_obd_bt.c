#include "carlink/bt_transport.h"
#include "carlink/obd_protocol.h"
#include "carlink/vehicle_telemetry.h"

/* clang-format off */
/* CMocka exige stdarg.h, stddef.h, setjmp.h e stdint.h antes de cmocka.h */
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <cmocka.h>
/* clang-format on */

typedef struct {
    uint8_t last_packet[CARLINK_BT_MAX_PACKET_SIZE];
    size_t last_len;
    int call_count;
} test_bt_sink_t;

static int capture_bt_write(const uint8_t *data, size_t len, void *ctx) {
    test_bt_sink_t *sink = (test_bt_sink_t *)ctx;
    if (sink == NULL || data == NULL || len > sizeof(sink->last_packet)) {
        return -1;
    }
    (void)memcpy(sink->last_packet, data, len);
    sink->last_len = len;
    sink->call_count++;
    return 0;
}

static void test_obd_parse_and_decode_rpm_speed_temp(void **state) {
    (void)state;

    carlink_telemetry_t telemetry;
    carlink_telemetry_init(&telemetry, 42000U);

    carlink_obd_frame_t frame;
    assert_int_equal(carlink_obd_parse_hex_frame("41 0C 1A F8", &frame), CARLINK_OBD_OK);
    assert_int_equal(carlink_obd_apply_frame(&frame, &telemetry), CARLINK_OBD_OK);
    assert_int_equal(telemetry.engine_rpm, 1726U);

    assert_int_equal(carlink_obd_parse_hex_frame("41 0D 50", &frame), CARLINK_OBD_OK);
    assert_int_equal(carlink_obd_apply_frame(&frame, &telemetry), CARLINK_OBD_OK);
    assert_int_equal(telemetry.vehicle_speed_kmh, 80U);

    assert_int_equal(carlink_obd_parse_hex_frame("41 05 96", &frame), CARLINK_OBD_OK);
    assert_int_equal(carlink_obd_apply_frame(&frame, &telemetry), CARLINK_OBD_OK);
    assert_int_equal(telemetry.coolant_temp_c, 110);
    assert_true((telemetry.alert_flags & CARLINK_ALERT_OVERHEAT) != 0U);
}

static void test_obd_rejects_invalid_frames(void **state) {
    (void)state;

    carlink_obd_frame_t frame;
    assert_int_equal(carlink_obd_parse_hex_frame(NULL, &frame), CARLINK_OBD_ERR_NULL_PTR);
    assert_int_equal(carlink_obd_parse_hex_frame("42 0C 10 20", &frame), CARLINK_OBD_ERR_INVALID_MODE);
    assert_int_equal(carlink_obd_parse_hex_frame("41 0C 1", &frame), CARLINK_OBD_ERR_INVALID_LEN);
    assert_int_equal(carlink_obd_parse_hex_frame("41 ZZ 00", &frame), CARLINK_OBD_ERR_INVALID_LEN);
}

static void test_bt_pack_unpack_and_crc_detection(void **state) {
    (void)state;

    const char *msg = "{\"rpm\":2400,\"speed_kmh\":95}";
    uint8_t packet[CARLINK_BT_MAX_PACKET_SIZE] = {0};
    size_t packet_len = 0U;

    assert_int_equal(
        carlink_bt_pack_frame(7U, (const uint8_t *)msg, strlen(msg), packet, sizeof(packet), &packet_len),
        CARLINK_BT_OK
    );

    uint8_t seq = 0U;
    uint8_t unpacked[CARLINK_BT_MAX_PAYLOAD_SIZE] = {0};
    size_t unpacked_len = 0U;

    assert_int_equal(
        carlink_bt_unpack_frame(packet, packet_len, &seq, unpacked, sizeof(unpacked), &unpacked_len),
        CARLINK_BT_OK
    );
    assert_int_equal(seq, 7U);
    assert_int_equal(unpacked_len, strlen(msg));
    assert_memory_equal(unpacked, msg, unpacked_len);

    /* Corrompe 1 bit no payload e garante que o CRC-16 bloqueia o pacote */
    packet[CARLINK_BT_HEADER_SIZE + 2U] ^= 0x01U;
    assert_int_equal(
        carlink_bt_unpack_frame(packet, packet_len, &seq, unpacked, sizeof(unpacked), &unpacked_len),
        CARLINK_BT_ERR_CRC_MISMATCH
    );
}

static void test_bt_send_telemetry_end_to_end(void **state) {
    (void)state;

    carlink_telemetry_t telemetry;
    carlink_telemetry_init(&telemetry, 99999U);
    telemetry.engine_rpm = 3100U;
    telemetry.vehicle_speed_kmh = 100U;
    telemetry.coolant_temp_c = 90;
    telemetry.battery_mv = 11500U;
    assert_true(carlink_telemetry_add_dtc(&telemetry, "P0301", true));
    (void)carlink_telemetry_evaluate_alerts(&telemetry);

    test_bt_sink_t sink = {.last_len = 0U, .call_count = 0};
    carlink_bt_channel_t channel = {
        .write_cb = capture_bt_write,
        .ctx = &sink,
        .sequence = 3U,
    };

    assert_int_equal(carlink_bt_send_telemetry(&channel, &telemetry), CARLINK_BT_OK);
    assert_int_equal(sink.call_count, 1);
    assert_int_equal(channel.sequence, 4U);

    uint8_t seq = 0U;
    uint8_t json_buf[CARLINK_BT_MAX_PAYLOAD_SIZE + 1U] = {0};
    size_t json_len = 0U;
    assert_int_equal(
        carlink_bt_unpack_frame(
            sink.last_packet,
            sink.last_len,
            &seq,
            json_buf,
            CARLINK_BT_MAX_PAYLOAD_SIZE,
            &json_len
        ),
        CARLINK_BT_OK
    );
    json_buf[json_len] = '\0';
    assert_non_null(strstr((const char *)json_buf, "\"rpm\":3100"));
    assert_non_null(strstr((const char *)json_buf, "\"P0301\""));
}

int main(void) {
    const struct CMUnitTest tests[] = {
        cmocka_unit_test(test_obd_parse_and_decode_rpm_speed_temp),
        cmocka_unit_test(test_obd_rejects_invalid_frames),
        cmocka_unit_test(test_bt_pack_unpack_and_crc_detection),
        cmocka_unit_test(test_bt_send_telemetry_end_to_end),
    };

    return cmocka_run_group_tests(tests, NULL, NULL);
}
