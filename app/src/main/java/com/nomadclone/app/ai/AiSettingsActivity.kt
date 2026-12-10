package com.nomadclone.app.ai

import android.app.Activity
import android.os.Bundle
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast

/**
 * AI Settings: Base URL + API Key + Model, Test Connection (GET /models, hasil asli),
 * Save ke app storage lokal. Tidak ada default baked.
 */
class AiSettingsActivity : Activity() {

    private lateinit var store: AiConfigStore
    private lateinit var etBaseUrl: EditText
    private lateinit var etApiKey: EditText
    private lateinit var etModel: EditText
    private lateinit var testResult: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = SharedPrefsAiConfigStore(this)
        val cfg = store.load()

        val pad = (resources.displayMetrics.density * 12).toInt()

        fun label(text: String): TextView = TextView(this).apply { this.text = text }
        fun field(hint: String, value: String, password: Boolean = false): EditText =
            EditText(this).apply {
                this.hint = hint
                setText(value)
                if (password) {
                    transformationMethod = android.text.method.PasswordTransformationMethod.getInstance()
                }
            }

        etBaseUrl = field("http://127.0.0.1:8080/v1 atau https://gudangom.atenom.web.id/v1", cfg.baseUrl)
        etApiKey = field("API Key (BYO)", cfg.apiKey, password = true)
        etModel = field("auto / deepseek-v4 / gpt-4o", cfg.model)
        testResult = TextView(this).apply { text = "" }

        val btnTest = Button(this).apply { text = "Test Connection" }
        btnTest.setOnClickListener { testConnection() }

        val btnSave = Button(this).apply { text = "Save" }
        btnSave.setOnClickListener { saveAndFinish() }

        val root = ScrollView(this).apply {
            addView(LinearLayout(this@AiSettingsActivity).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(pad, pad, pad, pad)
                addView(label("Base URL (OpenAI-compatible)"))
                addView(etBaseUrl)
                addView(label("API Key"))
                addView(etApiKey)
                addView(label("Model"))
                addView(etModel)
                addView(btnTest)
                addView(testResult)
                addView(btnSave)
            })
        }
        setContentView(root)
    }

    private fun testConnection() {
        val cfg = currentConfig()
        testResult.text = "Testing..."
        Thread {
            val result = AiClient(cfg).listModels()
            runOnUiThread {
                when (result) {
                    is AiClient.Result.Ok -> {
                        // Tampilkan list model asli dari API
                        val models = try {
                            val json = org.json.JSONObject(result.body)
                            val data = json.optJSONArray("data")
                            if (data != null) (0 until data.length()).take(20)
                                .mapNotNull { data.optJSONObject(it)?.optString("id") }
                                .joinToString("\n")
                            else result.body.take(800)
                        } catch (e: Exception) { result.body.take(800) }
                        testResult.text = "OK:\n$models"
                    }
                    is AiClient.Result.Err -> testResult.text = "ERROR (asli dari server):\n${result.message}"
                }
            }
        }.start()
    }

    private fun currentConfig(): AiConfig = AiConfig(
        baseUrl = etBaseUrl.text.toString().trim(),
        apiKey = etApiKey.text.toString().trim(),
        model = etModel.text.toString().trim()
    )

    private fun saveAndFinish() {
        val cfg = currentConfig()
        if (cfg.baseUrl.isBlank()) {
            Toast.makeText(this, "Base URL tidak boleh kosong (atau kosongkan semua untuk disable AI)", Toast.LENGTH_SHORT).show()
            return
        }
        store.save(cfg)
        Toast.makeText(this, "Saved", Toast.LENGTH_SHORT).show()
        finish()
    }
}
