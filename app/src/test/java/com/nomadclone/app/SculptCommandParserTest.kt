package com.nomadclone.app.ai

import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

/**
 * Unit test SculptCommandParser: parsing jawaban AI -> batch ops ternormalisasi.
 * Error asli: op rusak -> Invalid dengan pesan; bukan silent-ignore maupun fake-success.
 */
class SculptCommandParserTest {

    private val summary = JSONObject(
        """{"vertexCount":100,"faceCount":198,"bboxMin":[-1.0,-1.0,-1.0],"bboxMax":[1.0,1.0,1.0]}"""
    )

    private fun reply(body: String) = "```sculptops\n$body\n```"

    private fun parseValid(body: String): SculptCommandParser.ParseResult.Valid {
        val r = SculptCommandParser.parse(reply(body), summary)
        assertTrue("expected Valid, got: $r", r is SculptCommandParser.ParseResult.Valid)
        return r as SculptCommandParser.ParseResult.Valid
    }

    private fun parseInvalid(body: String): SculptCommandParser.ParseResult.Invalid {
        val r = SculptCommandParser.parse(reply(body), summary)
        assertTrue("expected Invalid, got: $r", r is SculptCommandParser.ParseResult.Invalid)
        return r as SculptCommandParser.ParseResult.Invalid
    }

    @Test
    fun parse_noOpsBlock_returnsNone() {
        val r = SculptCommandParser.parse("Ini jawaban biasa tanpa perintah.", summary)
        assertTrue(r is SculptCommandParser.ParseResult.None)
    }

    @Test
    fun parse_validSingleOp_flatObjectForNative() {
        val v = parseValid(
            """[{"type":0,"regionKind":0,"center":[0.0,1.0,0.0],"radius":0.5,"strength":0.8}]"""
        )
        assertEquals(1, v.opCount)
        val op = JSONObject(v.batchJson).getJSONArray("ops").getJSONObject(0)
        assertEquals(0, op.getInt("type"))
        assertEquals(0, op.getInt("regionKind"))
        assertEquals(0.8, op.getDouble("strength"), 1e-6)
    }

    @Test
    fun parse_validBoxRegion() {
        val v = parseValid(
            """[{"type":1,"regionKind":1,"boxMin":[-1,-1,-1],"boxMax":[1,1,1],"amount":0.2}]"""
        )
        val op = JSONObject(v.batchJson).getJSONArray("ops").getJSONObject(0)
        assertEquals(1, op.getInt("regionKind"))
        assertEquals(0.2, op.getDouble("amount"), 1e-6)
    }

    @Test
    fun parse_multipleOps_allKept() {
        val v = parseValid(
            """[{"type":0,"regionKind":0,"center":[0,1,0],"radius":0.5,"strength":0.5},
                {"type":2,"regionKind":1,"boxMin":[-1,-1,-1],"boxMax":[1,1,1],"factor":2.0}]"""
        )
        assertEquals(2, v.opCount)
    }

    @Test
    fun parse_invalidType_isInvalidWithError() {
        val inv = parseInvalid(
            """[{"type":9,"regionKind":0,"center":[0,0,0],"radius":1.0,"strength":0.5}]"""
        )
        assertTrue(inv.error.contains("type"))
    }

    @Test
    fun parse_strengthOutOfRange_isInvalid() {
        parseInvalid("""[{"type":0,"regionKind":0,"center":[0,0,0],"radius":1.0,"strength":1.5}]""")
    }

    @Test
    fun parse_missingRegion_isInvalid() {
        parseInvalid("""[{"type":0,"strength":0.5}]""")
    }

    @Test
    fun parse_inflateAmountZero_isInvalid() {
        parseInvalid("""[{"type":1,"regionKind":0,"center":[0,0,0],"radius":1.0,"amount":0.0}]""")
    }

    @Test
    fun parse_scaleFactorOutOfRange_isInvalid() {
        parseInvalid("""[{"type":2,"regionKind":0,"center":[0,0,0],"radius":1.0,"factor":20.0}]""")
    }

    @Test
    fun parse_missingType_isInvalid() {
        parseInvalid("""[{"regionKind":0,"center":[0,0,0],"radius":1.0,"strength":0.5}]""")
    }

    @Test
    fun parse_malformedJsonBlock_isInvalid() {
        val r = SculptCommandParser.parse("```sculptops\n[{\"type\":0,\n```", summary)
        assertTrue(r is SculptCommandParser.ParseResult.Invalid)
    }

    @Test
    fun parse_emptyOpsArray_returnsNone() {
        val r = SculptCommandParser.parse("```sculptops\n[]\n```", summary)
        assertTrue(r is SculptCommandParser.ParseResult.None)
    }
}
