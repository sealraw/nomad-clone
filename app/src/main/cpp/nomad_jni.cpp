#include <jni.h>
#include <android/log.h>
#include "mesh/Mesh.h"
#include "mesh/MeshIO.h"
#include "sculpt/SculptEngine.h"
#include "render/Renderer.h"
#include "render/Camera.h"

#define LOG_TAG "nomad"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)

namespace {
    nomad::SculptEngine g_engine;
    nomad::Renderer g_renderer;
    nomad::Camera g_camera;
}

using nomad::SculptEngine;
using nomad::Vec3;
using nomad::Mesh;
using nomad::MeshIO;

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onSurfaceCreated(JNIEnv*, jobject) {
    g_renderer.init();
    // MVP: mulai dengan sphere primitive sebagai kanvas sculpt
    g_engine.resetToPrimitive(SculptEngine::Primitive::Sphere);
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onSurfaceChanged(JNIEnv*, jobject, jint w, jint h) {
    g_renderer.resize(w, h);
    g_camera.setViewport(w, h);
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onDrawFrame(JNIEnv*, jobject) {
    g_renderer.render(g_engine, g_camera);
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onStart(JNIEnv* env, jobject, jobject ctx) {
    LOGI("nomad-clone started (MVP: viewport + sculpt dasar; import/export via fase berikut)");
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onPause(JNIEnv*, jobject) {}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onResume(JNIEnv*, jobject) {}


// Touch handling MVP: 1 pointer = sculpt stroke, 2 pointer = orbit.
// MotionEvent subset: 0=DOWN 1=MOVE 2=UP
struct TouchState { bool down = false; bool orbiting = false; float x2 = 0, y2 = 0; };
static TouchState g_touch;
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onTouchEvent(JNIEnv*, jobject,
        jint action, jfloat x, jfloat y, jint pointerCount) {
    if (pointerCount >= 2) {
        if (action == 0) { g_touch.x2 = x; g_touch.y2 = y; g_touch.orbiting = true; }
        else if (action == 1 && g_touch.orbiting) {
            g_camera.orbitDelta(x - g_touch.x2, y - g_touch.y2);
            g_touch.x2 = x; g_touch.y2 = y;
        } else if (action == 2) g_touch.orbiting = false;
        return;
    }
    Vec3 o, d, hit, n;
    if (action == 0) {
        g_touch.down = true;
        g_camera.screenRay(x, y, o, d);
        if (g_engine.raycast(o, d, hit, n))
            g_engine.strokeBegin(hit);
    } else if (action == 1 && g_touch.down) {
        g_camera.screenRay(x, y, o, d);
        if (g_engine.raycast(o, d, hit, n))
            g_engine.strokeMove(hit, Vec3(hit - o));
    } else if (action == 2) {
        g_touch.down = false;
        g_engine.strokeEnd();
    }
}

// ---------- Sculpt parameter API (dipanggil dari UI) ----------
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setBrush(JNIEnv*, jobject, jint id) {
    if (id >= 0 && id <= 4) g_engine.setBrush(static_cast<SculptEngine::Brush>(id));
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setRadius(JNIEnv*, jobject, jfloat r) { g_engine.setRadius(r); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setIntensity(JNIEnv*, jobject, jfloat i) { g_engine.setIntensity(i); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setSymmetry(JNIEnv*, jobject, jboolean s) { g_engine.setSymmetryX(s); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_undo(JNIEnv*, jobject) { g_engine.undo(); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_resetPrimitive(JNIEnv*, jobject, jint id) {
    if (id >= 0 && id <= 2)
        g_engine.resetToPrimitive(static_cast<SculptEngine::Primitive>(id));
}

// ---------- Mesh I/O (paths datang dari SAF via JNI string) ----------
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nomadclone_app_NativeLib_importMesh(JNIEnv* env, jobject, jstring jpath, jint format) {
    if (!jpath) return JNI_FALSE;
    const char* cpath = env->GetStringUTFChars(jpath, (unsigned char*)nullptr);
    std::string path(cpath);
    env->ReleaseStringUTFChars(jpath, cpath);
    Mesh m; std::string err;
    bool ok = false;
    switch (format) {
        case 0: ok = MeshIO::loadOBJ(path, m, err); break;
        case 1: ok = MeshIO::loadSTL(path, m, err); break;
        case 2: ok = MeshIO::loadPLY(path, m, err); break;
        default: err = "format id out of range"; break;
    }
    if (!ok) { LOGI("import failed: %s", err.c_str()); return JNI_FALSE; }
    g_engine.mesh = std::move(m);
    g_engine.undoStack.clear();
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_nomadclone_app_NativeLib_exportMesh(JNIEnv* env, jobject, jstring jpath, jint format) {
    if (!jpath) return JNI_FALSE;
    const char* cpath = env->GetStringUTFChars(jpath, (unsigned char*)nullptr);
    std::string path(cpath);
    env->ReleaseStringUTFChars(jpath, cpath);
    std::string err;
    bool ok = false;
    switch (format) {
        case 0: ok = MeshIO::saveOBJ(path, g_engine.mesh, err); break;
        case 1: ok = MeshIO::saveSTL(path, g_engine.mesh, err); break;
        default: err = "format id out of range"; break;
    }
    if (!ok) { LOGI("export failed: %s", err.c_str()); return JNI_FALSE; }
    return JNI_TRUE;
}
