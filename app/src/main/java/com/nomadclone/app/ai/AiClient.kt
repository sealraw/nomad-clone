package com.nomadclone.app.ai

import org.json.JSONArray
import org.json.JSONObject
import okhttp3.MediaType.Companion.toMediaTypeOrNull
import java.util.concurrent.TimeUnit

/**
 * Client OpenAI-compatible minimal: GET /models, POST /chat/completions (stream=false).
 * Semua error dibawa ke caller sebagai AiHttpError dengan body asli dari server —
 * TIDAK ada fallback/purapura sukses.
 */
class AiClient(private val config: AiConfig) {

    sealed class Result {
        data class Ok(val body: String) : Result()
        data class Err(val message: String) : Result()
    }

    data class ChatMessage(
        val role: String,                 // "system" | "user" | "assistant"
        val text: String,
        val imagesBase64: List<String> = emptyList() // raw base64 JPEG (tanpa prefix data:)
    ) {
        /** OpenAI vision format: content array dengan text + image_url (data URL). */
        fun toJson(): JSONObject {
            val obj = JSONObject()
            obj.put("role", role)
            if (imagesBase64.isEmpty()) {
                obj.put("content", text)
            } else {
                val content = JSONArray()
                if (text.isNotBlank()) {
                    content.put(JSONObject().put("type", "text").put("text", text))
                }
                for (b64 in imagesBase64) {
                    content.put(
                        JSONObject()
                            .put("type", "image_url")
                            .put("image_url", JSONObject().put("url", "data:image/jpeg;base64,$b64"))
                    )
                }
                obj.put("content", content)
            }
            return obj
        }
    }

    private val http = okhttp3.OkHttpClient.Builder()
        .connectTimeout(15, TimeUnit.SECONDS)
        .readTimeout(120, TimeUnit.SECONDS)   // LLM bisa lambat
        .writeTimeout(60, TimeUnit.SECONDS)
        .build()

    /** GET {base}/v1/models — untuk Test Connection. */
    fun listModels(): Result = execute("GET", config.url("/models"), null, useAuth = true)

    /** POST {base}/v1/chat/completions. */
    fun chat(messages: List<ChatMessage>, temperature: Double = 0.7): Result {
        val payload = JSONObject()
            .put("model", config.model)
            .put("messages", JSONArray().apply { messages.forEach { put(it.toJson()) } })
            .put("stream", false)
        if (temperature != 0.7) payload.put("temperature", temperature)
        return execute("POST", config.url("/chat/completions"), payload, useAuth = true)
    }

    /** Ekstrak jawaban asisten dari body chat/completions. Return null jika format tidak dikenal (body asli tetap tersedia untuk ditampilkan). */
    fun extractAssistantText(chatBody: String): String? {
        return try {
        val json = JSONObject(chatBody)
        val choices = json.optJSONArray("choices") ?: return null
        if (choices.length() == 0) return null
        val message = choices.getJSONObject(0).optJSONObject("message") ?: return null
        when (val content = message.opt("content")) {
            is String -> content.ifBlank { null }
            is org.json.JSONArray -> buildString {
                for (i in 0 until content.length()) {
                    val part = content.optJSONObject(i) ?: continue
                    if (part.optString("type") == "text") append(part.optString("text"))
                }
            }.ifBlank { null }
            else -> null
        }
        } catch (e: Exception) { null }
    }

    private fun execute(method: String, url: String, jsonBody: JSONObject?, useAuth: Boolean): Result {
        if (config.baseUrl.isBlank()) return Result.Err("AI not configured — set Base URL & API Key in AI Settings")
        val builder = okhttp3.Request.Builder().url(url)
        if (useAuth && config.apiKey.isNotBlank()) {
            builder.header("Authorization", "Bearer ${config.apiKey}")
        }
        when (method) {
            "GET" -> builder.get()
            "POST" -> builder.post(
                okhttp3.RequestBody.create(
                    "application/json; charset=utf-8".toMediaTypeOrNull(),
                    jsonBody.toString()
                )
            )
            else -> return Result.Err("Unsupported method: $method")
        }
        return try {
            http.newCall(builder.build()).execute().use { resp ->
                val body = resp.body?.string() ?: ""
                if (resp.isSuccessful) Result.Ok(body)
                else Result.Err("HTTP ${resp.code}: ${body.ifBlank { resp.message }}")
            }
        } catch (e: Exception) {
            Result.Err("Connection failed: ${e.javaClass.simpleName}: ${e.message ?: "no detail"}")
        }
    }
}
