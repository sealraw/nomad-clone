package com.nomadclone.app.ai

import org.json.JSONObject
import org.junit.Test
import org.junit.Assert.*

class ChatPayloadTest {

    private val client = AiClient(AiConfig("http://x/v1", "k", "m"))

    @Test
    fun textOnlyMessage_contentIsPlainString() {
        val msg = AiClient.ChatMessage("user", "halo")
        val json = msg.toJson()
        assertEquals("halo", json.getString("content"))
        assertEquals("user", json.getString("role"))
    }

    @Test
    fun visionMessage_contentArrayHasTextPlusImageUrls() {
        val msg = AiClient.ChatMessage("user", "buatkan sculpt bulat",
            imagesBase64 = listOf("AAA=", "BBB="))
        val json = msg.toJson()
        val content = json.getJSONArray("content")
        assertEquals(3, content.length())
        assertEquals("text", content.getJSONObject(0).getString("type"))
        assertEquals("buatkan sculpt bulat", content.getJSONObject(0).getString("text"))
        assertEquals("image_url", content.getJSONObject(1).getString("type"))
        assertEquals("data:image/jpeg;base64,AAA=",
            content.getJSONObject(1).getJSONObject("image_url").getString("url"))
    }

    @Test
    fun chatPayload_structure() {
        val msg = ChatMessageBuilder.userMessage("prompt", listOf(
            ReferenceView(ViewLabel.FRONT, "AAA="),
            ReferenceView(ViewLabel.LEFT, "BBB=")
        ))
        val json = msg.toJson()
        val content = json.getJSONArray("content")
        val textPart = content.getJSONObject(0).getString("text")
        assertTrue(textPart.contains("prompt"))
        assertTrue(textPart.contains("View: FRONT"))
        assertTrue(textPart.contains("View: LEFT"))
        // gambar sesuai urutan view
        assertEquals("data:image/jpeg;base64,AAA=",
            content.getJSONObject(1).getJSONObject("image_url").getString("url"))
        assertEquals("data:image/jpeg;base64,BBB=",
            content.getJSONObject(2).getJSONObject("image_url").getString("url"))
    }

    @Test
    fun viewsCaption_oneLinePerView() {
        val caption = ChatMessageBuilder.viewsCaption(listOf(
            ReferenceView(ViewLabel.TOP, "x")
        ))
        assertEquals("View: TOP", caption)
    }

    @Test
    fun extractAssistantText_plainContent() {
        val body = JSONObject()
            .put("choices", org.json.JSONArray()
                .put(JSONObject().put("message", JSONObject().put("content", "jawaban asli"))))
        assertEquals("jawaban asli", client.extractAssistantText(body.toString()))
    }

    @Test
    fun extractAssistantText_visionArrayContent() {
        val content = org.json.JSONArray()
            .put(JSONObject().put("type", "image_url"))
            .put(JSONObject().put("type", "text").put("text", "step 1\nstep 2"))
        val body = JSONObject()
            .put("choices", org.json.JSONArray()
                .put(JSONObject().put("message", JSONObject().put("content", content))))
        assertEquals("step 1\nstep 2", client.extractAssistantText(body.toString()))
    }

    @Test
    fun extractAssistantText_unknownFormat_returnsNull() {
        assertNull(client.extractAssistantText("plain garbage"))
        assertNull(client.extractAssistantText(JSONObject().put("choices", org.json.JSONArray()).toString()))
    }

    @Test
    fun viewLabel_cyclesForChipToggle() {
        assertEquals(ViewLabel.BACK, ViewLabel.FRONT.next())
        assertEquals(ViewLabel.FRONT, ViewLabel.TOP.next())
        assertEquals(5, ViewLabel.values().size)
    }

    @Test
    fun userMessage_withoutViews_isTextOnly() {
        val msg = ChatMessageBuilder.userMessage("prompt only", emptyList())
        assertTrue(msg.imagesBase64.isEmpty())
        assertEquals("prompt only", msg.toJson().getString("content"))
    }
}
