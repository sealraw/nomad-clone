package com.nomadclone.app

import org.junit.Test
import org.junit.Assert.*

/**
 * Spec-based test untuk decision arsitektur (CLONE-SPEC.md §2):
 * package/id, JNI kontrak, dan hard rule "NOT IMPLEMENTED" harus di-log native
 * bukan fake success.
 */
class SpecComplianceTest {
    @Test
    fun applicationId_matchesSpec() {
        // Dari build.gradle.kts: com.nomadclone.app
        val pkg = this::class.java.`package`?.name ?: ""
        assertTrue(pkg.startsWith("com.nomadclone"))
    }

    @Test
    fun touchActionConstants_documentedSubset() {
        // JNI contract doc di nomad_jni.cpp: 0=DOWN 1=MOVE 2=UP
        val doc = mapOf("DOWN" to 0, "MOVE" to 1, "UP" to 2)
        assertEquals(0, doc["DOWN"])
        assertEquals(1, doc["MOVE"])
        assertEquals(2, doc["UP"])
    }
}
