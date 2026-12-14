#ifndef CARLINK_JNI_BRIDGE_H
#define CARLINK_JNI_BRIDGE_H

#ifdef __ANDROID__
#include <jni.h>

JNIEXPORT jstring JNICALL Java_com_carlink_multimedia_ObdBridge_nativeDecodeAndSerialize(
    JNIEnv *env,
    jobject thiz,
    jstring raw_obd_frame,
    jlong timestamp_ms
);
#endif /* __ANDROID__ */

#endif /* CARLINK_JNI_BRIDGE_H */
