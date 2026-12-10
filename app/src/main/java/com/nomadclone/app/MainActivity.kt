package com.nomadclone.app

import android.app.Activity
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.MotionEvent
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class MainActivity : Activity() {
    private lateinit var glView: GLSurfaceView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        NativeLib.ensureLoaded()

        glView = GLSurfaceView(this)
        glView.setEGLContextClientVersion(3)
        glView.setRenderer(object : GLSurfaceView.Renderer {
            override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                NativeLib.onSurfaceCreated()
            }
            override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                NativeLib.onSurfaceChanged(width, height)
            }
            override fun onDrawFrame(gl: GL10?) {
                NativeLib.onDrawFrame()
            }
        })
        glView.setPreserveEGLContextOnPause(true)
        setContentView(glView)

        NativeLib.onStart(this)
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        // Forward ke native: action 0=DOWN 1=MOVE 2=UP, pointer pertama
        val action = when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> 0
            MotionEvent.ACTION_MOVE -> 1
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> 2
            else -> -1
        }
        if (action >= 0) {
            NativeLib.onTouchEvent(
                action,
                event.getX(0),
                event.getY(0),
                event.pointerCount
            )
        }
        return true
    }

    override fun onPause() {
        super.onPause()
        glView.onPause()
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
    }
}

/** JNI bridge ke libnomad.so. Fitur belum jadi dilaporkan native secara jujur sebagai "NOT IMPLEMENTED". */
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
}
