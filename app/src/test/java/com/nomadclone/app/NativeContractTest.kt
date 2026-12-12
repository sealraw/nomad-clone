package com.nomadclone.app

import org.junit.Test
import org.junit.Assert.*

/**
 * Test kontrak perilaku sculpt engine via referensi JVM.
 * Native engine di-test via instrumented build di CI (assembleDebug + smoke).
 * Di sini: verifikasi JNI symbol table konsisten dengan libnomad.so contract.
 */
class NativeContractTest {
    @Test
    fun jniBridgeMethods_matchNativeSurface() {
        // Daftar method native yang harus ada di libnomad.so (nama JNI eksplisit)
        val expected = listOf(
            "onStart", "onSurfaceCreated", "onSurfaceChanged", "onDrawFrame",
            "onPause", "onResume", "onTouchEvent"
        )
        val declared = NativeLib::class.java.declaredMethods.map { it.name }.toSet()
        for (m in expected) assertTrue("Missing JNI method: $m", m in declared)
    }

    @Test
    fun jniSculptCommandMethods_matchNativeSurface() {
        val expected = listOf("getSceneSummary", "snapshotMesh", "restoreMesh", "applySculptOps",
                              "maskInvert", "maskClear", "hasMask")
        val declared = NativeLib::class.java.declaredMethods.map { it.name }.toSet()
        for (m in expected) assertTrue("Missing JNI sculpt command method: $m", m in declared)
    }

    @Test
    fun nativeLib_loadsOrFailsGracefullyOnNonAndroid() {
        val ok = try {
            NativeLib.ensureLoaded()
        } catch (e: UnsatisfiedLinkError) {
            false
        }
        assertFalse("JVM desktop tidak seharusnya bisa load android .so", ok)
    }
}
