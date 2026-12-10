package com.nomadclone.app.ai

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.view.View
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.ByteArrayOutputStream

/**
 * Chat AI: list message + input + send. OpenAI-compatible /chat/completions, stream=false.
 * Multi-view reference: attach beberapa gambar + label FRONT/BACK/LEFT/RIGHT/TOP.
 * Fitur opsional: belum dikonfigurasi → "AI not configured", NO fake response.
 * AI mesh generation = NOT IMPLEMENTED (AI hanya memberi deskripsi/instruksi sculpting).
 */
class ChatActivity : Activity() {

    companion object {
        private const val REQ_PICK_IMAGE = 201
        private const val MAX_VIEWS = 5
        private val VIEW_LABELS = ViewLabel.values().map { it.display }
    }

    private lateinit var store: AiConfigStore
    private lateinit var messageList: LinearLayout
    private lateinit var input: EditText
    private lateinit var sendButton: Button

    // Multi-view state: uri string -> label display (bisa diganti user)
    private data class PendingView(val uri: Uri, var label: ViewLabel)
    private val pendingViews = mutableListOf<PendingView>()
    private lateinit var viewsBar: LinearLayout

    private val chatHistory = mutableListOf<AiClient.ChatMessage>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = SharedPrefsAiConfigStore(this)

        messageList = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(24, 24, 24, 24)
        }
        input = EditText(this).apply {
            hint = "Prompt (mis. 'buatkan sculpt bulat sesuai referensi ini')"
            maxLines = 4
        }
        viewsBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
        }

        sendButton = Button(this).apply { text = "Send" }
        sendButton.setOnClickListener { onSend() }

        val btnAddView = Button(this).apply { text = "Add Reference View" }
        btnAddView.setOnClickListener { pickImages() }

        val btnClear = Button(this).apply { text = "Clear" }
        btnClear.setOnClickListener {
            chatHistory.clear()
            pendingViews.clear()
            refreshViewsBar()
            messageList.removeAllViews()
            appendBubble("Chat cleared.", isUser = false)
        }

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            addView(ScrollView(this@ChatActivity).apply {
                addView(messageList)
            }, LinearLayout.LayoutParams(0, 0, 1f))
            addView(viewsBar)
            addView(LinearLayout(this@ChatActivity).apply {
                orientation = LinearLayout.HORIZONTAL
                addView(btnAddView)
                addView(btnClear)
            })
            addView(input, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
            addView(sendButton, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
        setContentView(root)

        if (!store.load().isConfigured) {
            appendBubble("AI not configured — set Base URL & API Key in AI Settings", isUser = false)
            sendButton.isEnabled = false
        } else {
            appendBubble("AI ready. Attach reference views (optional), then send your prompt. AI mesh generation: NOT IMPLEMENTED — AI hanya memberi instruksi sculpting manual.", isUser = false)
        }
    }

    private fun pickImages() {
        if (pendingViews.size >= MAX_VIEWS) {
            toast("Max $MAX_VIEWS reference views")
            return
        }
        val intent = Intent(Intent.ACTION_GET_CONTENT).apply {
            type = "image/*"
            putExtra(Intent.EXTRA_ALLOW_MULTIPLE, true)
        }
        startActivityForResult(Intent.createChooser(intent, "Pilih gambar referensi"), REQ_PICK_IMAGE)
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != REQ_PICK_IMAGE || resultCode != RESULT_OK || data == null) return
        val uris = mutableListOf<Uri>()
        data.clipData?.let { clip ->
            for (i in 0 until clip.itemCount) uris.add(clip.getItemAt(i).uri)
        } ?: data.data?.let { uris.add(it) }
        for (uri in uris) {
            if (pendingViews.size >= MAX_VIEWS) break
            // Label default: urutan view yang belum dipakai
            val used = pendingViews.map { it.label }.toSet()
            val next = ViewLabel.values().firstOrNull { it !in used } ?: ViewLabel.FRONT
            pendingViews.add(PendingView(uri, next))
        }
        refreshViewsBar()
    }

    private fun refreshViewsBar() {
        viewsBar.removeAllViews()
        pendingViews.forEachIndexed { idx, pv ->
            val chip = Button(this).apply {
                text = "${pv.label.display} (tap ganti)"
                setOnClickListener { pv.label = pv.label.next(); refreshViewsBar() }
            }
            viewsBar.addView(chip)
        }
        viewsBar.visibility = if (pendingViews.isEmpty()) View.GONE else View.VISIBLE
    }

    private fun onSend() {
        val cfg = store.load()
        if (!cfg.isConfigured) {
            appendBubble("AI not configured — set Base URL & API Key in AI Settings", isUser = false)
            return
        }
        val prompt = input.text.toString().trim()
        if (prompt.isBlank() && pendingViews.isEmpty()) return

        sendButton.isEnabled = false
        appendBubble(prompt.ifBlank { "(images only)" }, isUser = true)

        // Compress + encode gambar di thread IO
        Thread {
            val views = pendingViews.mapNotNull { pv ->
                try {
                    val bytes = readBytes(pv.uri)
                    if (bytes == null) null
                    else ImageCompressor.compressToBase64(bytes)?.let { b64 ->
                        ReferenceView(pv.label, b64)
                    }
                } catch (e: Exception) {
                    runOnUiThread { appendBubble("Gagal baca gambar (${pv.label.display}): ${e.message}", isUser = false) }
                    null
                }
            }
            val userMsg = ChatMessageBuilder.userMessage(prompt, views)
            chatHistory.add(userMsg)

            val client = AiClient(cfg)
            val result = client.chat(listOf(
                AiClient.ChatMessage(
                    role = "system",
                    text = "You are a sculpting assistant for Nomad Sculpt-like app. Berikan instruksi sculpting langkah demi langkah (brush, area, intensitas). AI mesh generation NOT IMPLEMENTED — jangan berpura-pura menghasilkan mesh."
                ),
                userMsg
            ))
            runOnUiThread {
                sendButton.isEnabled = true
                when (result) {
                    is AiClient.Result.Ok -> {
                        val reply = client.extractAssistantText(result.body)
                        appendBubble(reply ?: result.body.take(2000), isUser = false)
                        // simpan assistant reply ke history
                        (reply ?: result.body.take(2000)).let {
                            chatHistory.add(AiClient.ChatMessage(role = "assistant", text = it))
                        }
                    }
                    is AiClient.Result.Err -> {
                        appendBubble("ERROR (asli dari API):\n${result.message}", isUser = false)
                        // roll back pesan user yang gagal
                        chatHistory.removeAll { it === userMsg }
                    }
                }
                pendingViews.clear()
                refreshViewsBar()
            }
        }.start()
        input.setText("")
    }

    private fun readBytes(uri: Uri): ByteArray? {
        contentResolver.openInputStream(uri)?.use { input ->
            val buf = ByteArrayOutputStream()
            input.copyTo(buf)
            return buf.toByteArray()
        }
        return null
    }

    private fun appendBubble(text: String, isUser: Boolean) {
        val tv = TextView(this).apply {
            this.text = text
            setPadding(32, 24, 32, 24)
            setBackgroundColor(if (isUser) Color.rgb(50, 90, 140) else Color.rgb(70, 70, 70))
            setTextColor(Color.WHITE)
        }
        val wrap = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = if (isUser) android.view.Gravity.END else android.view.Gravity.START
            addView(tv, LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                setMargins(8, 8, 8, 8)
            })
        }
        messageList.addView(wrap)
        (messageList.parent as? ScrollView)?.fullScroll(ScrollView.FOCUS_DOWN)
    }

    private fun toast(msg: String) = Toast.makeText(this, msg, Toast.LENGTH_SHORT).show()
}
