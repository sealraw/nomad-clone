package com.nomadclone.app.ai

import org.json.JSONArray
import org.json.JSONObject

/**
 * Parser jawaban AI menjadi batch sculpt ops untuk NativeLib.applySculptOps.
 *
 * Format dari AI (code fence):
 * ```sculptops
 * [{"type":0,"regionKind":0,"center":[x,y,z],"radius":r,"strength":s}, ...]
 * ```
 *
 * Kontrak native (nomad_jni.cpp parseOpJson): op flat object angka:
 *   type: 0=Smooth 1=Inflate 2=Scale 3=Mirror 4=Crease 5=Flatten
 *   regionKind: 0=sphere (center+radius) 1=box (boxMin+boxMax)
 * Range param dicerminkan dari SculptOps.cpp validate():
 *   Smooth/Crease/Flatten: strength (0,1]; Crease juga depth (0,1]
 *   Inflate: amount [-1,1] nonzero; Scale: factor [0.1,10]; Mirror: axis [0,2]
 *
 * Prinsip: error asli. Op tidak valid -> Invalid dengan pesan eksplisit,
 * TIDAK di-drop senyap dan TIDAK dipurapura sukses. Op valid semua -> Valid(batchJson).
 * Tidak ada blok ops sama sekali -> None (jawaban biasa, bukan error).
 */
object SculptCommandParser {

    sealed class ParseResult {
        data class Valid(val batchJson: String, val opCount: Int) : ParseResult()
        data class Invalid(val error: String) : ParseResult()
        object None : ParseResult()
    }

    fun parse(aiReply: String, sceneSummary: JSONObject?): ParseResult {
        val block = extractOpsBlock(aiReply) ?: return ParseResult.None
        val arr: JSONArray = try {
            JSONArray(block)
        } catch (e: Exception) {
            return ParseResult.Invalid("sculptops block is not valid JSON: ${e.message}")
        }
        if (arr.length() == 0) return ParseResult.None

        val ops = JSONArray()
        val errors = mutableListOf<String>()
        for (i in 0 until arr.length()) {
            val raw = arr.optJSONObject(i)
            if (raw == null) {
                errors.add("op[$i]: not a JSON object")
                continue
            }
            val err = validateOp(raw)
            if (err != null) {
                errors.add("op[$i]: $err")
            } else {
                ops.put(raw)
            }
        }
        if (errors.isNotEmpty()) {
            return ParseResult.Invalid(errors.joinToString("; "))
        }
        return ParseResult.Valid(
            batchJson = JSONObject().put("ops", ops).toString(),
            opCount = ops.length()
        )
    }

    /** Ambil isi code fence ```sculptops ...``` (blok pertama). Null jika tidak ada. */
    fun extractOpsBlock(reply: String): String? {
        val marker = "```sculptops"
        val start = reply.indexOf(marker) ?: return null
        val bodyStart = reply.indexOf('\n', start)
        if (bodyStart == -1) return null
        val end = reply.indexOf("```", bodyStart)
        val body = if (end == -1) reply.substring(bodyStart + 1) else reply.substring(bodyStart + 1, end)
        return body.trim()
    }

    /** Return pesan error jika op tidak valid, null jika valid. */
    private fun validateOp(o: JSONObject): String? {
        if (!o.has("type")) return "missing type"
        val type = o.optInt("type", -1)
        if (type !in 0..5) return "invalid type $type (expected 0..5)"
        if (!o.has("regionKind")) return "missing regionKind"
        val regionKind = o.optInt("regionKind", -1)
        if (regionKind == 0) {
            if (!o.has("center")) return "sphere region missing center"
            if (o.optDouble("radius", -1.0) <= 0.0) return "sphere region radius must be > 0"
        } else if (regionKind == 1) {
            if (!o.has("boxMin") || !o.has("boxMax")) return "box region missing boxMin/boxMax"
        } else {
            return "invalid regionKind $regionKind (expected 0=sphere, 1=box)"
        }
        return when (type) {
            0, 4, 5 -> { // Smooth, Crease, Flatten
                val s = o.optDouble("strength", -1.0)
                if (s <= 0.0 || s > 1.0) "strength out of range (0,1]"
                else if (type == 4) { // Crease
                    val d = o.optDouble("depth", -1.0)
                    if (d <= 0.0 || d > 1.0) "depth out of range (0,1]" else null
                } else null
            }
            1 -> { // Inflate
                val a = o.optDouble("amount", 0.0)
                if (a < -1.0 || a > 1.0 || a == 0.0) "amount out of range [-1,1], nonzero" else null
            }
            2 -> { // Scale
                val f = o.optDouble("factor", -1.0)
                if (f < 0.1 || f > 10.0) "factor out of range [0.1,10]" else null
            }
            else -> { // Mirror
                val ax = o.optInt("axis", -1)
                if (ax !in 0..2) "axis out of range [0,2] (0=X,1=Y,2=Z)" else null
            }
        }
    }
}
