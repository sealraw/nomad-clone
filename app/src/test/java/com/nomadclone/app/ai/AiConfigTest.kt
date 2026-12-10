package com.nomadclone.app.ai

import org.junit.Test
import org.junit.Assert.*

class AiConfigTest {

    @Test
    fun isConfigured_falseWhenAnyFieldBlank() {
        assertFalse(AiConfig().isConfigured)
        assertFalse(AiConfig(baseUrl = "http://x/v1").isConfigured)
        assertFalse(AiConfig(baseUrl = "http://x/v1", apiKey = "k").isConfigured)
        assertFalse(AiConfig(baseUrl = "", apiKey = "k", model = "m").isConfigured)
    }

    @Test
    fun isConfigured_trueWhenAllSet() {
        assertTrue(AiConfig("http://127.0.0.1:8080/v1", "sk-test", "auto").isConfigured)
    }

    @Test
    fun url_appendsPathWithoutDoubleSlash() {
        val cfg = AiConfig(baseUrl = "http://127.0.0.1:8080/v1/", apiKey = "k", model = "m")
        assertEquals("http://127.0.0.1:8080/v1/models", cfg.url("/models"))
        assertEquals("http://127.0.0.1:8080/v1/chat/completions", cfg.url("/chat/completions"))
    }

    @Test
    fun toString_hidesApiKey() {
        val cfg = AiConfig("http://x/v1", "super-secret-key", "m")
        val s = cfg.toString()
        assertFalse("apiKey tidak boleh bocor di toString", s.contains("super-secret-key"))
        assertTrue(s.contains("<set,hidden>"))
    }

    @Test
    fun store_saveLoadRoundtrip() {
        val store = InMemoryAiConfigStore()
        val cfg = AiConfig("https://gudangom.atenom.web.id/v1", "k123", "deepseek-v4")
        store.save(cfg)
        assertEquals(cfg, store.load())
    }
}
