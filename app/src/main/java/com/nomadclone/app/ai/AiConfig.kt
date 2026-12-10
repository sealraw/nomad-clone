package com.nomadclone.app.ai

/**
 * Konfigurasi AI BYO-key. Tidak ada default baked — kosong = belum dikonfigurasi.
 * apiKey tidak pernah di-log dan tidak pernah masuk toString().
 */
data class AiConfig(
    val baseUrl: String = "",
    val apiKey: String = "",
    val model: String = ""
) {
    val isConfigured: Boolean
        get() = baseUrl.isNotBlank() && apiKey.isNotBlank() && model.isNotBlank()

    /** baseUrl dinormalisasi: buang trailing slash sebelum append path. */
    fun url(path: String): String = baseUrl.trimEnd('/') + path

    override fun toString(): String =
        "AiConfig(baseUrl=$baseUrl, model=$model, apiKey=${if (apiKey.isBlank()) "<empty>" else "<set,hidden>"})"
}

/** Abstraksi storage supaya bisa di-unit-test di JVM tanpa Android. */
interface AiConfigStore {
    fun load(): AiConfig
    fun save(config: AiConfig)
}

/** In-memory impl untuk unit test. Android impl pakai SharedPreferences. */
class InMemoryAiConfigStore(initial: AiConfig = AiConfig()) : AiConfigStore {
    private var current = initial
    override fun load(): AiConfig = current
    override fun save(config: AiConfig) { current = config }
}
