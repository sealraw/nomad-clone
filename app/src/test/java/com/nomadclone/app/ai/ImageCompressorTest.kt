package com.nomadclone.app.ai

import org.junit.Test
import org.junit.Assert.*

class ImageCompressorTest {

    @Test
    fun scaleFactor_noScaleNeeded() {
        assertEquals(1f, ImageCompressor.scaleFactor(500, 300), 0.001f)
        assertEquals(1f, ImageCompressor.scaleFactor(1024, 1024), 0.001f)
    }
    @Test
    fun scaleFactor_landscape() {
        assertEquals((1024f / 2000).toDouble(), ImageCompressor.scaleFactor(2000, 1000).toDouble(), 0.001)
    }

    @Test
    fun scaleFactor_portrait() {
        assertEquals((1024f / 3000).toDouble(), ImageCompressor.scaleFactor(1500, 3000).toDouble(), 0.001)
    }

    @Test
    fun scaleFactor_invalidInput_safe() {
        assertEquals(1f, ImageCompressor.scaleFactor(0, 100), 0.001f)
        assertEquals(1f, ImageCompressor.scaleFactor(-1, -1), 0.001f)
    }
}
