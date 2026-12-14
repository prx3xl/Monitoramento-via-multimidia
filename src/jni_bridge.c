#include "carlink/jni_bridge.h"

#include "carlink/bt_transport.h"
#include "carlink/obd_protocol.h"
#include "carlink/vehicle_telemetry.h"

#ifdef __ANDROID__
#include <android/log.h>
#include <jni.h>

#include <stddef.h>
#include <stdint.h>

#define CARLINK_LOG_TAG "CarLinkJNI"

JNIEXPORT jstring JNICALL Java_com_carlink_multimedia_ObdBridge_nativeDecodeAndSerialize(
    JNIEnv *env,
    jobject thiz,
    jstring raw_obd_frame,
    jlong timestamp_ms
) {
    (void)thiz;

    if (env == NULL || raw_obd_frame == NULL) {
        return NULL;
    }

    const char *ascii = (*env)->GetStringUTFChars(env, raw_obd_frame, NULL);
    if (ascii == NULL) {
        return NULL;
    }

    carlink_obd_frame_t frame;
    carlink_telemetry_t telemetry;
    carlink_telemetry_init(&telemetry, (uint32_t)timestamp_ms);

    const carlink_obd_status_t parse_status = carlink_obd_parse_hex_frame(ascii, &frame);
    (*env)->ReleaseStringUTFChars(env, raw_obd_frame, ascii);

    if (parse_status != CARLINK_OBD_OK) {
        __android_log_print(ANDROID_LOG_WARN, CARLINK_LOG_TAG, "Frame OBD invalido: %d", parse_status);
        return NULL;
    }

    if (carlink_obd_apply_frame(&frame, &telemetry) != CARLINK_OBD_OK) {
        return NULL;
    }

    char json_out[CARLINK_BT_MAX_PAYLOAD_SIZE] = {0};
    if (carlink_bt_serialize_telemetry_json(&telemetry, json_out, sizeof(json_out), NULL) !=
        CARLINK_BT_OK) {
        return NULL;
    }

    return (*env)->NewStringUTF(env, json_out);
}
#else
/* Compilacao em host desktop mantem unidade de traducao valida sem dependencias NDK */
typedef int carlink_jni_host_stub_t;
#endif /* __ANDROID__ */
