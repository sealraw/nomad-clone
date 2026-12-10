package com.nomadclone.app.ai

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.util.Base64
import java.io.ByteArrayOutputStream

/** Kompresi gambar untuk vision payload: max dimension 1024, JPEG q80. */
object ImageCompressor {

    const val MAX_DIM = 1024
    const val JPEG_QUALITY = 80

    /** Scale factor untuk fit dalam MAX_DIM x MAX_DIM (1.0 = tidak perlu scale). Pure math, testable. */
    fun scaleFactor(width: Int, height: Int, maxDim: Int = MAX_DIM): Float {
        if (width <= 0 || height <= 0) return 1f
        val largest = maxOf(width, height)
        return if (largest <= maxDim) 1f else maxDim.toFloat() / largest
    }

    /** Decode → sample → scale → JPEG → base64 (tanpa prefix data:). null = decode gagal (bitmapFactory), error asli dilempar. */
    fun compressToBase64(bytes: ByteArray): String? {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(bytes, 0, bytes.size, bounds)
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null

        // inSampleSize power-of-2 terdekat di bawah target, lalu exact scale
        val scale = scaleFactor(bounds.outWidth, bounds.outHeight)
        var sample = 1
        if (scale < 1f) {
            var w = bounds.outWidth
            var h = bounds.outHeight
            while (w / 2 >= MAX_DIM || h / 2 >= MAX_DIM) {
                w /= 2; h /= 2; sample *= 2
            }
        }
        val opts = BitmapFactory.Options().apply { inSampleSize = sample }
        val bitmap = BitmapFactory.decodeByteArray(bytes, 0, bytes.size, opts) ?: return null

        val out = ByteArrayOutputStream()
        val scaled = if (scale < 1f && sample == 1) {
            Bitmap.createScaledBitmap(
                bitmap,
                (bitmap.width * scale).toInt().coerceAtLeast(1),
                (bitmap.height * scale).toInt().coerceAtLeast(1),
                true
            )
        } else bitmap

        scaled.compress(Bitmap.CompressFormat.JPEG, JPEG_QUALITY, out)
        return Base64.encodeToString(out.toByteArray(), Base64.NO_WRAP)
    }
}
