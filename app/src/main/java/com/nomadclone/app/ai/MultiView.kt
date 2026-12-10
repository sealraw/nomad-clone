package com.nomadclone.app.ai

/**
 * Multi-view reference: label standar per gambar + caption otomatis.
 * Pure logic — testable di JVM.
 */
enum class ViewLabel(val display: String) {
    FRONT("FRONT"), BACK("BACK"), LEFT("LEFT"), RIGHT("RIGHT"), TOP("TOP");

    fun next(): ViewLabel = values()[(ordinal + 1) % values().size]
    companion object {
        fun from(name: String): ViewLabel? = values().firstOrNull { it.name == name }
    }
}

data class ReferenceView(
    val label: ViewLabel,
    val imageBase64: String  // compressed JPEG base64
)

/** Builder pesan chat dari prompt + referensi multi-view. */
object ChatMessageBuilder {

    /** Caption otomatis per view: "View: FRONT" — dipisah newline di text part. */
    fun viewsCaption(views: List<ReferenceView>): String =
        views.joinToString("\n") { "View: ${it.label.display}" }

    /**
     * Pesan user lengkap: prompt + caption view di text, gambar di content array.
     * Tanpa gambar → text-only message.
     */
    fun userMessage(prompt: String, views: List<ReferenceView>): AiClient.ChatMessage {
        val text = if (views.isEmpty()) prompt
        else "$prompt\n\n${viewsCaption(views)}"
        return AiClient.ChatMessage(
            role = "user",
            text = text,
            imagesBase64 = views.map { it.imageBase64 }
        )
    }
}
