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

    // Sculpt parameters (kontrak: brush id 0=Draw 1=Inflate 2=Flatten 3=Smooth 4=Move; primitive 0=Sphere 1=Cube 2=Plane)
    external fun setBrush(id: Int)
    external fun setRadius(r: Float)
    external fun setIntensity(i: Float)
    external fun setSymmetry(s: Boolean)
    external fun undo()
    external fun resetPrimitive(id: Int)

    // Mesh I/O (format: 0=OBJ 1=STL 2=PLY import; 0=OBJ 1=STL export)
    external fun importMesh(path: String, format: Int): Boolean
    external fun exportMesh(path: String, format: Int): Boolean
}
