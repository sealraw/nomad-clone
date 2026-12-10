package com.nomadclone.app.ai

import android.content.Context
import android.content.SharedPreferences
import org.json.JSONObject

/** SharedPreferences-backed store (private mode). Key tidak pernah di-log. */
class SharedPrefsAiConfigStore(context: Context) : AiConfigStore {
    private val prefs: SharedPreferences =
        context.getSharedPreferences("ai_config", Context.MODE_PRIVATE)

    override fun load(): AiConfig {
        val raw = prefs.getString("config", null) ?: return AiConfig()
        return try {
            val json = JSONObject(raw)
            AiConfig(
                baseUrl = json.optString("baseUrl", ""),
                apiKey = json.optString("apiKey", ""),
                model = json.optString("model", "")
            )
        } catch (e: Exception) {
            AiConfig()
        }
    }

    override fun save(config: AiConfig) {
        val json = JSONObject()
            .put("baseUrl", config.baseUrl)
            .put("apiKey", config.apiKey)
            .put("model", config.model)
        prefs.edit().putString("config", json.toString()).apply()
    }
}
