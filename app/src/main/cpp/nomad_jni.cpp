#include <jni.h>
#include <android/log.h>
#include "mesh/Mesh.h"
#include "mesh/MeshIO.h"
#include "sculpt/SculptEngine.h"
#include "sculpt/SculptOps.h"
#include "sculpt/Mask.h"
#include "sculpt/Paint.h"
#include "render/Renderer.h"
#include "render/Camera.h"
#include <cstdio>
#include <algorithm>
#include <vector>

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
using nomad::SculptOps;

    static const char* brushName(SculptEngine::Brush b) {
        switch (b) {
            case SculptEngine::Brush::Draw:    return "draw";
            case SculptEngine::Brush::Inflate: return "inflate";
            case SculptEngine::Brush::Flatten: return "flatten";
            case SculptEngine::Brush::Smooth:  return "smooth";
            case SculptEngine::Brush::Move:    return "move";
        }
        return "unknown";
    }

    // Parser JSON minimal untuk satu op ternormalisasi (tanpa nested object; array angka saja).
    static bool jsonFindVec3(const std::string& s, const std::string& key, Vec3& out) {
        size_t k = s.find("\"" + key + "\"");
        if (k == std::string::npos) return false;
        k = s.find('[', k);
        if (k == std::string::npos) return false;
        size_t e = s.find(']', k);
        if (e == std::string::npos) return false;
        float v[3] = {0,0,0};
        if (sscanf(s.substr(k+1, e-k-1).c_str(), "%f,%f,%f", &v[0], &v[1], &v[2]) != 3) return false;
        out = Vec3(v[0], v[1], v[2]);
        return true;
    }
    static bool jsonFindNum(const std::string& s, const std::string& key, float& out) {
        size_t k = s.find("\"" + key + "\"");
        if (k == std::string::npos) return false;
        k = s.find(':', k);
        if (k == std::string::npos) return false;
        return sscanf(s.c_str() + k + 1, "%f", &out) == 1;
    }

    static void parseOpJson(const std::string& s, SculptOps::Op& op, std::string& err) {
        float type = -1, regionKind = -1, radius = 0, strength = -1, amount = 0, factor = 1, axis = 0, depth = 0;
        Vec3 center, boxMin, boxMax;
        bool haveType = jsonFindNum(s, "type", type);
        bool haveRegion = jsonFindNum(s, "regionKind", regionKind);
        jsonFindNum(s, "radius", radius);
        jsonFindNum(s, "strength", strength);
        jsonFindNum(s, "amount", amount);
        jsonFindNum(s, "factor", factor);
        jsonFindNum(s, "axis", axis);
        jsonFindNum(s, "depth", depth);
        jsonFindVec3(s, "center", center);
        jsonFindVec3(s, "boxMin", boxMin);
        jsonFindVec3(s, "boxMax", boxMax);
        if (!haveType || type < 0 || type > 5) { err = "invalid op type"; return; }
        op.type = static_cast<SculptOps::Type>((int)type);
        if (regionKind == 0) op.region = SculptOps::Region::sphere(center, radius);
        else if (regionKind == 1) op.region = SculptOps::Region::box(boxMin, boxMax);
        else { err = "invalid regionKind (0=sphere, 1=box)"; return; }
        op.strength = strength >= 0 ? strength : op.strength;
        op.amount = amount; op.factor = factor; op.axis = (int)axis; op.depth = depth;
    }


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


// Touch handling:
//  - 1 pointer pada mesh       = sculpt stroke
//  - 1 pointer di luar mesh    = orbit
//  - 2 pointer                 = pinch zoom + pan
// MotionEvent subset: 0=DOWN 1=MOVE 2=UP
struct TouchState {
    bool stroking = false, orbiting = false, pinching = false;
    float x = 0, y = 0;        // single-pointer last
    float x2 = 0, y2 = 0;      // pointer pertama (orbit/pinch anchor)
    float pinchDist0 = 0;      // jarak awal pinch
    float midX0 = 0, midY0 = 0; // midpoint awal pinch
};
static TouchState g_touch;
static int g_maskMode = 0; // 0=sculpt 1=mask paint 2=mask erase
static int g_paintMode = 0; // 1 = vertex paint stroke aktif
static float g_paintColor[3] = {1.f, 0.f, 0.f}; // warna brush paint (default merah)

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onTouchEvent(JNIEnv*, jobject,
        jint action, jfloat x, jfloat y, jint pointerCount) {
    // action: 0=DOWN 1=MOVE 2=UP/CANCEL 5=POINTER_DOWN 6=POINTER_UP (satu jari masih aktif)
    if (pointerCount >= 2) {
        if (action == 0 || action == 5) {
            // Transisi 1→2: mulai pinch; akhiri stroke/orbit 1-jari.
            if (g_touch.stroking) { g_engine.strokeEnd(); g_touch.stroking = false; }
            g_touch.stroking = false; g_touch.orbiting = false;
            g_touch.pinching = true;
            g_touch.x2 = x; g_touch.y2 = y;
        } else if (action == 1) {
            // MOVE dengan 2 jari: midpoint berubah → pan (zoom via onPinch dari Kotlin).
            g_camera.panDelta(x - g_touch.x2, y - g_touch.y2);
            g_touch.x2 = x; g_touch.y2 = y;
        }
        // action == 2/6 dengan pointerCount>=2: satu jari naik, tunggu transisi di bawah.
        return;
    }
    if (action == 6) {
        // Transisi 2→1: re-anchor ke surviving pointer — TANPA orbit jump.
        g_touch.pinching = false;
        g_touch.orbiting = false;
        g_touch.x = x; g_touch.y = y;
        return;
    }
    Vec3 o, d, hit, n;
    if (action == 0) {
        g_touch.x = x; g_touch.y = y;
        g_camera.screenRay(x, y, o, d);
        if (g_engine.raycast(o, d, hit, n)) {
            g_touch.stroking = true;
            if (g_paintMode == 1) nomad::Paint::brushPaint(g_engine.mesh, hit, g_engine.radius,
                                                           g_paintColor[0], g_paintColor[1], g_paintColor[2]);
            else if (g_maskMode == 1) nomad::Mask::paint(g_engine.mesh, hit, g_engine.radius, 1.f);
            else if (g_maskMode == 2) nomad::Mask::erase(g_engine.mesh, hit, g_engine.radius);
            else g_engine.strokeBegin(hit);
        } else {
            g_touch.stroking = false;
            g_touch.orbiting = true;
        }
    } else if (action == 1) {
        if (g_touch.stroking) {
            g_camera.screenRay(x, y, o, d);
            if (g_engine.raycast(o, d, hit, n)) {
                if (g_paintMode == 1) nomad::Paint::brushPaint(g_engine.mesh, hit, g_engine.radius,
                                                               g_paintColor[0], g_paintColor[1], g_paintColor[2]);
                else if (g_maskMode == 1) nomad::Mask::paint(g_engine.mesh, hit, g_engine.radius, 1.f);
                else if (g_maskMode == 2) nomad::Mask::erase(g_engine.mesh, hit, g_engine.radius);
                else g_engine.strokeMove(hit, Vec3(hit - o));
            }
        } else if (g_touch.orbiting) {
            g_camera.orbitDelta(x - g_touch.x, y - g_touch.y);
        }
        g_touch.x = x; g_touch.y = y;
    } else if (action == 2) {
        if (g_touch.stroking) g_engine.strokeEnd();
        g_touch.stroking = false;
        g_touch.orbiting = false;
    }
}

// Pinch zoom saja (pan dihandel native via midpoint MOVE 2-jari).
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_onPinch(JNIEnv*, jobject, jfloat scale, jfloat panDx, jfloat panDy) {
    (void)panDx; (void)panDy;
    g_camera.zoomDelta(1.f / scale - 1.f);
}

// ---------- Sculpt parameter API (dipanggil dari UI) ----------
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setBrush(JNIEnv*, jobject, jint id) {
    // id: 0-4 = brush, 5 = Mask Paint, 6 = Mask Erase, 7 = Vertex Paint (mode stroke di onTouchEvent).
    if (id >= 0 && id <= 4) g_engine.setBrush(static_cast<SculptEngine::Brush>(id));
    g_maskMode = id == 5 ? 1 : id == 6 ? 2 : 0;
    g_paintMode = id == 7 ? 1 : 0;
}

// ---------- Vertex Paint: warna brush + fill global ----------
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setPaintColor(JNIEnv*, jobject, jfloat r, jfloat g, jfloat b) {
    g_paintColor[0] = r; g_paintColor[1] = g; g_paintColor[2] = b;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_paintFill(JNIEnv*, jobject, jfloat r, jfloat g, jfloat b) {
    nomad::Paint::fill(g_engine.mesh, r, g, b);
}
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nomadclone_app_NativeLib_hasVertexColors(JNIEnv*, jobject) {
    return g_engine.mesh.colors.size() >= g_engine.mesh.vertexCount() * 3 ? JNI_TRUE : JNI_FALSE;
}

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setRadius(JNIEnv*, jobject, jfloat r) { g_engine.setRadius(r); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setIntensity(JNIEnv*, jobject, jfloat i) { g_engine.setIntensity(i); }

extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_setSymmetry(JNIEnv*, jobject, jboolean s) { g_engine.setSymmetryX(s); }

// ---------- Mask: paint via stroke (mode Mask di Kotlin), invert/clear global ----------
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_maskStroke(JNIEnv*, jobject, jfloat x, jfloat y, jfloat radius, jfloat value) {
    nomad::Vec3 o, d, hit, n;
    g_camera.screenRay(x, y, o, d);
    if (g_engine.raycast(o, d, hit, n))
        nomad::Mask::paint(g_engine.mesh, hit, radius, value);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_maskEraseStroke(JNIEnv*, jobject, jfloat x, jfloat y, jfloat radius) {
    nomad::Vec3 o, d, hit, n;
    g_camera.screenRay(x, y, o, d);
    if (g_engine.raycast(o, d, hit, n))
        nomad::Mask::erase(g_engine.mesh, hit, radius);
}
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_maskInvert(JNIEnv*, jobject) { nomad::Mask::invert(g_engine.mesh); }
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_maskClear(JNIEnv*, jobject) { nomad::Mask::clear(g_engine.mesh); }
extern "C" JNIEXPORT jboolean JNICALL
Java_com_nomadclone_app_NativeLib_hasMask(JNIEnv*, jobject) {
    return nomad::Mask::countMasked(g_engine.mesh) > 0 ? JNI_TRUE : JNI_FALSE;
}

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
    g_engine.invalidateBVH();
    return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_nomadclone_app_NativeLib_restoreMesh(JNIEnv*, jobject, jint id) {
    if (id < 0) return JNI_FALSE;
    bool ok = g_engine.restoreUndoIndex((size_t)id);
    if (ok) g_engine.invalidateBVH();
    return ok ? JNI_TRUE : JNI_FALSE;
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

// ---------- Sculpt command layer (AI ops) ----------


static std::string meshSummaryJson() {
    const Mesh& m = g_engine.mesh;
    float mn[3] = {1e9f,1e9f,1e9f}, mx[3] = {-1e9f,-1e9f,-1e9f};
    for (size_t i = 0; i + 2 < m.positions.size(); i += 3)
        for (int k = 0; k < 3; ++k) {
            mn[k] = std::min(mn[k], m.positions[i+k]);
            mx[k] = std::max(mx[k], m.positions[i+k]);
        }
    if (m.positions.empty()) { mn[0]=mn[1]=mn[2]=0; mx[0]=mx[1]=mx[2]=0; }
    char buf[256];
    snprintf(buf, sizeof buf, "[%.4f,%.4f,%.4f]", mn[0], mn[1], mn[2]);
    std::string json = "{\"vertexCount\":" + std::to_string(m.vertexCount()) +
        ",\"faceCount\":" + std::to_string(m.faceCount()) +
        ",\"bboxMin\":" + buf;
    snprintf(buf, sizeof buf, "[%.4f,%.4f,%.4f]", mx[0], mx[1], mx[2]);
    json += ",\"bboxMax\":" + std::string(buf);
    json += std::string(",\"brush\":\"") + brushName(g_engine.brush) + "\"";
    snprintf(buf, sizeof buf, "%.3f", g_engine.radius);
    json += ",\"radius\":" + std::string(buf);
    snprintf(buf, sizeof buf, "%.3f", g_engine.intensity);
    json += ",\"intensity\":" + std::string(buf);
    json += ",\"symmetryX\":"; json += g_engine.symmetryX ? "true" : "false";
    json += "}";
    return json;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_nomadclone_app_NativeLib_getSceneSummary(JNIEnv* env, jobject) {
    return env->NewStringUTF(meshSummaryJson().c_str());
}

extern "C" JNIEXPORT jint JNICALL
Java_com_nomadclone_app_NativeLib_snapshotMesh(JNIEnv*, jobject) {
    g_engine.pushUndoPublic();
    return (jint)(g_engine.undoStack.size() - 1);
}


// Batch ops executor: parse minimal JSON op array dari Kotlin (sudah tervalidasi param-range),
// validasi final + eksekusi di C++ engine. Return per-op result.
extern "C" JNIEXPORT jstring JNICALL
Java_com_nomadclone_app_NativeLib_applySculptOps(JNIEnv* env, jobject, jstring jbatch) {
    if (!jbatch) return env->NewStringUTF("{\"ok\":false,\"error\":\"null batch\",\"results\":[],\"applied\":0}");
    const char* cbatch = env->GetStringUTFChars(jbatch, nullptr);
    std::string batch(cbatch);
    env->ReleaseStringUTFChars(jbatch, cbatch);

    // Format Kotlin: {"ops":[{...},...]} — parser minimal cari objek op satu per satu.
    // Struktur op sudah ternormalisasi Kotlin: {type:int, regionKind:int,
    //  center:[x,y,z], radius:f, boxMin:[x,y,z], boxMax:[x,y,z],
    //  strength:f, amount:f, factor:f, axis:i, depth:i? f}
    std::string results = "[";
    int applied = 0;
    size_t pos = batch.find("\"ops\"");
    if (pos == std::string::npos) {
        return env->NewStringUTF("{\"ok\":false,\"error\":\"missing ops array\",\"results\":[],\"applied\":0}");
    }
    pos = batch.find('[', pos);
    if (pos == std::string::npos) {
        return env->NewStringUTF("{\"ok\":false,\"error\":\"missing ops array\",\"results\":[],\"applied\":0}");
    }
    ++pos;
    bool any = false, allOk = true;
    while (true) {
        size_t objStart = batch.find('{', pos);
        if (objStart == std::string::npos) break;
        // cari akhir objek (brace matching sederhana, tanpa nested object di op)
        int depth = 0; size_t objEnd = objStart;
        for (size_t i = objStart; i < batch.size(); ++i) {
            if (batch[i] == '{') ++depth;
            else if (batch[i] == '}') { --depth; if (depth == 0) { objEnd = i; break; } }
        }
        std::string opStr = batch.substr(objStart, objEnd - objStart + 1);
        pos = objEnd + 1;
        any = true;

        SculptOps::Op op;
        std::string err;
        parseOpJson(opStr, op, err);
        bool ok = err.empty() && SculptOps::apply(g_engine.mesh, op, err);
        if (ok) ++applied; else allOk = false;
        if (results.size() > 1) results += ",";
        results += "{\"op\":" + opStr + ",\"ok\":" + (ok ? "true" : "false");
        if (!ok) {
            std::string esc;
            for (char ch : err) { if (ch=='"'||ch=='\\') esc += '\\'; esc += ch; }
            results += ",\"error\":\"" + esc + "\"";
        }
        results += "}";
    }
    results += "]";
    if (!any) {
        return env->NewStringUTF("{\"ok\":false,\"error\":\"no ops parsed\",\"results\":[],\"applied\":0}");
    }
    std::string out = "{\"ok\":" + std::string(allOk ? "true" : "false") +
        ",\"results\":" + results + ",\"applied\":" + std::to_string(applied) + "}";
    return env->NewStringUTF(out.c_str());
}

// ---------- Viewport capture (AI context: Send Viewport Screenshot) ----------
extern "C" JNIEXPORT void JNICALL
Java_com_nomadclone_app_NativeLib_requestViewportCapture(JNIEnv*, jobject) {
    g_renderer.requestCapture();
}

// Return jbyteArray RGBA atau null jika belum ada hasil. Dimensi via out int[2] {w,h}.
extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_nomadclone_app_NativeLib_takeViewportRgba(JNIEnv* env, jobject, jintArray outDims) {
    std::vector<uint8_t> rgba; int w = 0, h = 0;
    if (!g_renderer.takeCapture(rgba, w, h)) return nullptr;
    if (outDims) {
        jint dims[2] = {w, h};
        env->SetIntArrayRegion(outDims, 0, 2, dims);
    }
    jbyteArray arr = env->NewByteArray((jsize)rgba.size());
    env->SetByteArrayRegion(arr, 0, (jsize)rgba.size(), reinterpret_cast<const jbyte*>(rgba.data()));
    return arr;
}
