package com.nomadclone.app
import android.app.Activity
import com.nomadclone.app.ai.SharedPrefsAiConfigStore
import android.content.Intent
import android.opengl.GLSurfaceView
import android.net.Uri
import android.os.Bundle
import android.view.MotionEvent
import android.view.ViewGroup
import android.widget.Button
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.hypot

class MainActivity : Activity() {

    companion object {
        // Kontrak format bersama dengan nomad_jni.cpp
        const val FMT_OBJ = 0
        const val FMT_STL = 1
        const val FMT_PLY = 2
        private const val REQ_IMPORT = 101
        private const val REQ_EXPORT_OBJ = 102
        private const val REQ_EXPORT_STL = 103
    }

    private lateinit var glView: GLSurfaceView
    private lateinit var toolbar: LinearLayout

    // Pinch state
    private var pinchStartDist = 0f
    private var pinchStartMidX = 0f
    private var pinchStartMidY = 0f

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        NativeLib.ensureLoaded()

        glView = GLSurfaceView(this).apply {
            setEGLContextClientVersion(3)
            setRenderer(object : GLSurfaceView.Renderer {
                override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) = NativeLib.onSurfaceCreated()
                override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) = NativeLib.onSurfaceChanged(width, height)
                override fun onDrawFrame(gl: GL10?) = NativeLib.onDrawFrame()
            })
            setPreserveEGLContextOnPause(true)
        }

        toolbar = buildToolbar()

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            addView(toolbar, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
            addView(slidersRow(), LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
            addView(glView, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        }
        setContentView(root)
    }

    private fun toolbarButton(label: String, onClick: () -> Unit = {}): Button =
        Button(this).apply { text = label; setOnClickListener { onClick() } }

    private fun buildToolbar(): LinearLayout = LinearLayout(this).apply {
        orientation = LinearLayout.HORIZONTAL
        val scroll = HorizontalScrollView(this@MainActivity)
        // Brush: 0=Draw 1=Inflate 2=Flatten 3=Smooth 4=Move (kontrak nomad_jni.cpp)
        val tools = LinearLayout(this@MainActivity).apply {
            listOf("Draw" to 0, "Inflate" to 1, "Flatten" to 2, "Smooth" to 3, "Move" to 4)
                .forEach { (label, id) -> addView(toolbarButton(label) { NativeLib.setBrush(id) }) }
            addView(toolbarButton("Sym X").apply {
                setOnClickListener {
                    symmetryOn = !symmetryOn
                    NativeLib.setSymmetry(symmetryOn)
                    text = if (symmetryOn) "Sym X ✓" else "Sym X"
                }
            })
            addView(toolbarButton("Import") { openImportPicker() })
            addView(toolbarButton("OBJ") { openExportPicker(REQ_EXPORT_OBJ, "scene.obj") })
            addView(toolbarButton("STL") { openExportPicker(REQ_EXPORT_STL, "scene.stl") })
            addView(toolbarButton("AI Chat") {
                val cfg = SharedPrefsAiConfigStore(this@MainActivity).load()
                if (cfg.isConfigured) {
                    startActivity(android.content.Intent(this@MainActivity, com.nomadclone.app.ai.ChatActivity::class.java))
                } else {
                    toast("AI not configured — set Base URL & API Key in AI Settings")
                }
            })
            addView(toolbarButton("AI Settings") {
                startActivity(android.content.Intent(this@MainActivity, com.nomadclone.app.ai.AiSettingsActivity::class.java))
            })
            addView(toolbarButton("NOT IMPLEMENTED: layers/mask/paint/remesh/matcap/USD/FBX") {
                toast("Feature NOT IMPLEMENTED — lihat IMPLEMENTATION-PLAN.md Fase 5+")
            })
        }
        scroll.addView(tools)
        addView(scroll)
    }

    private var symmetryOn = true

    private fun slidersRow(): LinearLayout = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        fun slider(label: String, max: Int, init: Int, onChange: (Int) -> Unit): LinearLayout {
            val tv = TextView(this@MainActivity).apply { text = "$label: $init" }
            val sb = SeekBar(this@MainActivity).apply {
                setMax(max); progress = init
                setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
                    override fun onProgressChanged(s: SeekBar?, value: Int, fromUser: Boolean) {
                        tv.text = "$label: $value"
                        onChange(value)
                    }
                    override fun onStartTrackingTouch(s: SeekBar?) {}
                    override fun onStopTrackingTouch(s: SeekBar?) {}
                })
            }
            return LinearLayout(this@MainActivity).apply {
                orientation = LinearLayout.VERTICAL
                addView(tv); addView(sb)
            }
        }
        // Radius 2%..200% dari base 0.35 → JNI setRadius menerima nilai absolut
        addView(slider("Radius", 100, 35) { NativeLib.setRadius(it / 100f * 2f) })
        // Intensity 10%..200% dari base 0.5
        addView(slider("Intensity", 100, 50) { NativeLib.setIntensity(it / 100f * 2f) })
    }

    private fun openImportPicker() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
            putExtra(Intent.EXTRA_MIME_TYPES, arrayOf(
                "model/obj", "text/plain", "application/octet-stream", "model/stl", "application/sla"))
        }
        startActivityForResult(intent, REQ_IMPORT)
    }

    private fun openExportPicker(requestCode: Int, suggestedName: String) {
        val intent = Intent(Intent.ACTION_CREATE_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "application/octet-stream"
            putExtra(Intent.EXTRA_TITLE, suggestedName)
        }
        startActivityForResult(intent, requestCode)
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (resultCode != RESULT_OK || data?.data == null) return
        val uri: Uri = data.data!!
        when (requestCode) {
            REQ_IMPORT -> {
                val path = copyToCache(uri)
                if (path == null) {
                    toast("Import failed: cannot read stream")
                    return
                }
                val fmt = when {
                    path.endsWith(".ply", true) -> FMT_PLY
                    path.endsWith(".stl", true) -> FMT_STL
                    else -> FMT_OBJ
                }
                val ok = NativeLib.importMesh(path, fmt)
                toast(if (ok) "Import OK" else "Import failed (format tidak didukung / parse error)")
            }
            REQ_EXPORT_OBJ -> exportTo(uri, REQ_EXPORT_OBJ)
            REQ_EXPORT_STL -> exportTo(uri, REQ_EXPORT_STL)
        }
    }

    private fun exportTo(uri: Uri, requestCode: Int) {
        val path = resolveExportPath(uri, requestCode)
        toast(if (path != null) "Export OK" else "Export failed")
    }

    /** SAF stream → file cache agar MeshIO (stdio) bisa baca. */
    private fun copyToCache(uri: Uri): String? = runCatching {
        val name = contentResolver.query(uri, null, null, null, null)?.use { c ->
            val idx = c.getColumnIndex(android.provider.OpenableColumns.DISPLAY_NAME)
            if (idx >= 0 && c.moveToFirst()) c.getString(idx) else null
        } ?: "import.mesh"
        val ext = name.substringAfterLast('.', "")
        val f = java.io.File(cacheDir, "import_${System.currentTimeMillis()}.$ext")
        contentResolver.openInputStream(uri)!!.use { input ->
            f.outputStream().use { output -> input.copyTo(output) }
        }
        f.absolutePath
    }.getOrNull()

    /** Export: native menulis ke cache, lalu stream ke SAF target. */
    private fun resolveExportPath(uri: Uri, requestCode: Int): String? = runCatching {
        val cache = java.io.File(cacheDir, "export_${System.currentTimeMillis()}.mesh")
        val cachePath = cache.absolutePath
        val ok = when (requestCode) {
            REQ_EXPORT_OBJ -> NativeLib.exportMesh(cachePath, FMT_OBJ)
            REQ_EXPORT_STL -> NativeLib.exportMesh(cachePath, FMT_STL)
            else -> false
        }
        if (!ok || !cache.exists()) return@runCatching null
        contentResolver.openOutputStream(uri)!!.use { out ->
            cache.inputStream().use { input -> input.copyTo(out) }
        }
        cache.delete()
        cachePath
    }.getOrNull()

    private fun toast(msg: String) =
        Toast.makeText(this, msg, Toast.LENGTH_SHORT).show()

    override fun onTouchEvent(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                if (event.pointerCount == 2) {
                    pinchStartDist = pinchDist(event)
                    pinchStartMidX = midX(event); pinchStartMidY = midY(event)
                }
                forward(event)
            }
            MotionEvent.ACTION_MOVE -> {
                if (event.pointerCount >= 2 && pinchStartDist > 0f) {
                    val scale = pinchDist(event) / pinchStartDist
                    NativeLib.onPinch(scale,
                        midX(event) - pinchStartMidX, midY(event) - pinchStartMidY)
                    return true
                }
                forward(event)
            }
            MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                pinchStartDist = 0f
                forward(event)
            }
        }
        return true
    }

    private fun forward(event: MotionEvent) {
        val action = when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> 0
            MotionEvent.ACTION_MOVE -> 1
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> 2
            else -> -1
        }
        if (action >= 0 && event.pointerCount > 0) {
            NativeLib.onTouchEvent(action, event.getX(0), event.getY(0), event.pointerCount)
        }
    }

    private fun pinchDist(e: MotionEvent): Float =
        if (e.pointerCount >= 2) hypot(
            (e.getX(0) - e.getX(1)).toDouble(),
            (e.getY(0) - e.getY(1)).toDouble()).toFloat() else 0f

    private fun midX(e: MotionEvent): Float = if (e.pointerCount >= 2) (e.getX(0) + e.getX(1)) / 2f else e.getX(0)
    private fun midY(e: MotionEvent): Float = if (e.pointerCount >= 2) (e.getY(0) + e.getY(1)) / 2f else e.getY(0)

    override fun onPause() {
        super.onPause()
        glView.onPause()
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
    }
}
