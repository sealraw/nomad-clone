package com.nomadclone.app.ai

import android.app.Activity
import com.nomadclone.app.NativeLib
import org.json.JSONObject
import android.content.Intent
import android.graphics.Bitmap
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
import java.nio.ByteBuffer

/**
 * Chat AI: list message + input + send. OpenAI-compatible /chat/completions, stream=false.
 * Multi-view reference: attach beberapa gambar + label FRONT/BACK/LEFT/RIGHT/TOP.
 * Tool-calling sculpt ops: AI mengirim blok ```sculptops [...]; parser validasi → batch
 * ternormalisasi → UI CONFIRM/REJECT per batch → native applySculptOps (snapshot undo dulu).
 * Fitur opsional: belum dikonfigurasi → "AI not configured", NO fake response.
 * AI mesh generation = NOT IMPLEMENTED (AI hanya memodifikasi mesh via sculpt ops).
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
    private var pendingBatch: String? = null
    private var pendingSnapshotId: Int = -1
    private var viewportB64: String? = null
    private lateinit var confirmBar: LinearLayout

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
        confirmBar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            visibility = View.GONE
        }

        sendButton = Button(this).apply { text = "Send" }
        sendButton.setOnClickListener { onSend() }

        val btnAddView = Button(this).apply { text = "Add Reference View" }
        btnAddView.setOnClickListener { pickImages() }

        val btnViewport = Button(this).apply { text = "Send Viewport Screenshot" }
        btnViewport.setOnClickListener { sendViewportScreenshot() }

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
            addView(confirmBar)
            addView(LinearLayout(this@ChatActivity).apply {
                orientation = LinearLayout.HORIZONTAL
                addView(btnAddView)
                addView(btnViewport)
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
            appendBubble("AI ready. Attach reference views (optional), then send your prompt. AI bisa mengirim sculpt ops — konfirmasi sebelum diterapkan ke mesh. AI mesh generation: NOT IMPLEMENTED.", isUser = false)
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
                    if (pv.uri.scheme == "viewport") {
                        val b64 = viewportB64
                        viewportB64 = null
                        return@mapNotNull b64?.let { ReferenceView(pv.label, it) }
                    }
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

            val sceneSummary = try { NativeLib.getSceneSummary() } catch (e: Exception) { null }
            val client = AiClient(cfg)
            val result = client.chat(listOf(
                AiClient.ChatMessage(role = "system", text = systemPromptWithScene(sceneSummary)),
                userMsg
            ))
            runOnUiThread {
                sendButton.isEnabled = true
                when (result) {
                    is AiClient.Result.Ok -> {
                        val reply = client.extractAssistantText(result.body)
                        val text = reply ?: result.body.take(2000)
                        appendBubble(text, isUser = false)
                        chatHistory.add(AiClient.ChatMessage(role = "assistant", text = text))
                        handleSculptOpsReply(text)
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

    /** System prompt: peran + kontrak tool sculptops + ringkasan scene live dari native. */
    private fun systemPromptWithScene(sceneSummaryJson: String?): String {
        val summary = sceneSummaryJson ?: "(scene summary unavailable)"
        return "You are a sculpting assistant integrated in a Nomad-Sculpt-like Android app.\n" +
            "You CAN modify the mesh by emitting sculpt ops; you CANNOT generate meshes (NOT IMPLEMENTED).\n" +
            "Current scene state (JSON): $summary\n\n" +
            "To apply edits, emit a code fence exactly like:\n" +
            "```sculptops\n" +
            "[{\"type\":T,\"regionKind\":R, ...params}, ...]\n" +
            "```\n" +
            "type: 0=Smooth 1=Inflate 2=Scale 3=Mirror 4=Crease 5=Flatten\n" +
            "regionKind: 0=sphere {\"center\":[x,y,z],\"radius\":r} | 1=box {\"boxMin\":[x,y,z],\"boxMax\":[x,y,z]}\n" +
            "Params per type (validated, error if out of range):\n" +
            "  Smooth/Flatten: \"strength\" (0,1]; Crease: \"strength\" (0,1] and \"depth\" (0,1]\n" +
            "  Inflate: \"amount\" [-1,1] nonzero; Scale: \"factor\" [0.1,10]; Mirror: \"axis\" 0=X 1=Y 2=Z\n" +
            "Coordinates are world-space; use bboxMin/bboxMax from the scene state.\n" +
            "Ops run in order after explicit user confirmation (CONFIRM/REJECT per batch).\n" +
            "Without ops, answer with normal instructions only."
    }

    /** Deteksi blok sculptops pada jawaban AI: validasi → batch → tampilkan CONFIRM/REJECT. */
    private fun handleSculptOpsReply(text: String) {
        when (val parsed = SculptCommandParser.parse(text, null)) {
            is SculptCommandParser.ParseResult.None -> return
            is SculptCommandParser.ParseResult.Invalid ->
                appendBubble("AI ops INVALID (tidak dieksekusi): ${parsed.error}", isUser = false)
            is SculptCommandParser.ParseResult.Valid -> {
                // Snapshot undo untuk seluruh batch; di-restore oleh tombol Undo viewport bila perlu.
                pendingSnapshotId = try { NativeLib.snapshotMesh() } catch (e: Exception) { -1 }
                pendingBatch = parsed.batchJson
                showConfirmBar(parsed.opCount, parsed.batchJson)
            }
        }
    }

    private fun showConfirmBar(opCount: Int, batchJson: String) {
        confirmBar.removeAllViews()
        val label = TextView(this).apply {
            text = "$opCount op(s) ready — apply to mesh?"
            setPadding(16, 8, 16, 8)
            setTextColor(Color.WHITE)
        }
        val btnConfirm = Button(this).apply {
            text = "CONFIRM"
            setOnClickListener { executeBatch(batchJson) }
        }
        val btnReject = Button(this).apply {
            text = "REJECT"
            setOnClickListener {
                pendingBatch = null
                confirmBar.visibility = View.GONE
                appendBubble("Batch REJECTED — mesh untouched.", isUser = false)
            }
        }
        confirmBar.addView(label)
        confirmBar.addView(btnConfirm)
        confirmBar.addView(btnReject)
        confirmBar.visibility = View.VISIBLE
    }

    /** Eksekusi batch via native; snapshot undo sudah diambil di handleSculptOpsReply. */
    private fun executeBatch(batchJson: String) {
        confirmBar.visibility = View.GONE
        pendingBatch = null
        sendButton.isEnabled = false
        Thread {
            val resultJson = try {
                NativeLib.applySculptOps(batchJson)
            } catch (e: Exception) {
                "{\"ok\":false,\"error\":\"native call failed: ${e.message}\",\"results\":[],\"applied\":0}"
            }
            runOnUiThread {
                sendButton.isEnabled = true
                reportBatchResult(resultJson)
            }
        }.start()
    }

    /** Tampilkan hasil per-op asli dari native. */
    private fun reportBatchResult(resultJson: String) {
        val parsed = try { JSONObject(resultJson) } catch (e: Exception) {
            appendBubble("Batch result unparseable (asli):\n$resultJson", isUser = false)
            return
        }
        val applied = parsed.optInt("applied", 0)
        val ok = parsed.optBoolean("ok", false)
        val lines = mutableListOf(
            if (ok) "Batch applied: $applied op(s) OK."
            else "Batch PARTIAL/FAILED: $applied op(s) applied."
        )
        val results = parsed.optJSONArray("results")
        if (results != null) {
            for (i in 0 until results.length()) {
                val r = results.optJSONObject(i) ?: continue
                if (!r.optBoolean("ok", false)) {
                    lines.add("op[$i] FAILED: ${r.optString("error", "unknown")}")
                }
            }
        }
        if (pendingSnapshotId >= 0) {
            lines.add("Undo tersedia (snapshot #$pendingSnapshotId) via tombol Undo di toolbar viewport.")
        }
        appendBubble(lines.joinToString("\n"), isUser = false)
        pendingSnapshotId = -1
    }

    /**
     * Send Viewport Screenshot: capture frame GL berikutnya (native glReadPixels),
     * encode JPEG base64, tambahkan sebagai pending reference view berlabel VIEWPORT.
     * Gambar ikut ter-attach di pesan Send berikutnya. Error asli bila capture gagal.
     */
    private fun sendViewportScreenshot() {
        val dims = IntArray(2)
        NativeLib.requestViewportCapture()
        Thread {
            var rgba: ByteArray? = null
            // Capture dieksekusi di frame render berikutnya; poll maks ~2 detik.
            repeat(120) {
                if (rgba == null) rgba = NativeLib.takeViewportRgba(dims)
                Thread.sleep(16)
            }
            runOnUiThread {
                val data = rgba
                if (data == null || dims[0] <= 0) {
                    appendBubble("Viewport capture failed — no frame captured (viewport belum render?).", isUser = false)
                    return@runOnUiThread
                }
                try {
                    val bitmap = Bitmap.createBitmap(dims[0], dims[1], Bitmap.Config.ARGB_8888)
                    bitmap.copyPixelsFromBuffer(ByteBuffer.wrap(data))
                    val out = ByteArrayOutputStream()
                    bitmap.compress(Bitmap.CompressFormat.JPEG, 85, out)
                    bitmap.recycle()
                    val b64 = android.util.Base64.encodeToString(out.toByteArray(), android.util.Base64.NO_WRAP)
                    pendingViews.add(PendingView(android.net.Uri.parse("viewport://screenshot"), ViewLabel.FRONT))
                    // Simpan b64 agar tak perlu baca ulang uri "viewport://"
                    viewportB64 = b64
                    refreshViewsBar()
                    appendBubble("Viewport screenshot captured (${dims[0]}x${dims[1]}) — ter-attach di pesan berikutnya.", isUser = false)
                } catch (e: Exception) {
                    appendBubble("Viewport capture error (asli): ${e.message}", isUser = false)
                }
            }
        }.start()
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
