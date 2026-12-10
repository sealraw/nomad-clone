#pragma once
#include <stdint.h>
#include <string.h>
typedef int32_t jint; typedef uint8_t jboolean; typedef float jfloat;
typedef struct _jobject* jobject; typedef struct _jstring* jstring;
typedef struct JNIEnv_ JNIEnv;
struct JNIEnv_ {
    const char* GetStringUTFChars(jstring, unsigned char*) { return ""; }
    void ReleaseStringUTFChars(jstring, const char*) {}
};
#define JNIEXPORT
#define JNICALL
#define JNI_TRUE 1
#define JNI_FALSE 0
