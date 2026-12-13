package com.nomadclone.app

/** JNI bridge ke libnomad.so. Kontrak nama method = JNI di app/src/main/cpp/nomad_jni.cpp. */
object NativeLib {
    var loaded = false
        private set

    fun ensureLoaded(): Boolean {
        if (!loaded) {
            System.loadLibrary("nomad")
            loaded = true
        }
        return loaded
    }

    external fun onStart(ctx: android.content.Context)
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(width: Int, height: Int)
    external fun onDrawFrame()
    external fun onPause()
    external fun onResume()
    external fun onTouchEvent(action: Int, x: Float, y: Float, pointerCount: Int)

    external fun onPinch(scale: Float, panDx: Float, panDy: Float)

    external fun setBrush(id: Int)
    external fun setRadius(r: Float)
    external fun setIntensity(i: Float)
    external fun setSymmetry(s: Boolean)
    external fun undo()
    external fun resetPrimitive(id: Int)

    // Mask: setBrush(5)=mask paint mode, setBrush(6)=mask erase mode (stroke pakai radius brush)
    external fun maskInvert()
    external fun maskClear()
    external fun hasMask(): Boolean

    // Vertex Paint: setBrush(7)=paint stroke mode; warna brush + fill global
    external fun setPaintColor(r: Float, g: Float, b: Float)
    external fun paintFill(r: Float, g: Float, b: Float)
    external fun hasVertexColors(): Boolean

    // Mesh I/O (format: 0=OBJ 1=STL 2=PLY import; 0=OBJ 1=STL export)
    external fun importMesh(path: String, format: Int): Boolean
    external fun exportMesh(path: String, format: Int): Boolean

    // ---- Sculpt command layer (AI ops) ----
    /** Ringkasan scene JSON: {vertexCount, faceCount, bboxMin:[x,y,z], bboxMax:[x,y,z], brush, radius, intensity, symmetry} */
    external fun getSceneSummary(): String
    /** Snapshot positions → buffer id internal (max 20). Return id ≥ 0, atau -1 jika gagal. */
    external fun snapshotMesh(): Int
    /** Restore snapshot id (tidak menghapus). Return true jika id valid. */
    external fun restoreMesh(id: Int): Boolean
    /** Eksekusi batch ops JSON: {ops:[{op,region,...},...]}. Return JSON {ok, results:[{ok,op,error?}], applied:int} */
    external fun applySculptOps(batchJson: String): String

    // ---- Viewport capture (AI context: Send Viewport Screenshot) ----
    /** Minta capture frame berikutnya (dieksekusi di GL thread saat render). */
    external fun requestViewportCapture()
    /** Ambil hasil capture RGBA (row 0 = top) atau null jika belum siap. outDims = [w,h]. */
    external fun takeViewportRgba(outDims: IntArray): ByteArray?
}
