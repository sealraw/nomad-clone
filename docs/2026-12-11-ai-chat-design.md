# DESIGN — AI Chat Assistant (BYO-key) + Multi-View Vision

**Keputusan HTTP stack: Kotlin OkHttp 4.12, BUKAN Rust reqwest via JNI.**

| Kriteria | OkHttp | reqwest via JNI |
|---|---|---|
| CI build | Tambah 1 dependency Gradle, zero infra | Butuh Rust + cargo-ndk + 2 ABI cross-compile di CI (build time +~5-8 menit, cache Rust tools) |
| Fitur | HTTPS/TLS, timeout, connection pool — semua yang dibutuhkan chat | Sama, tapi harus manual JNI bridge + threading + error mapping |
| Risiko | Rendah | Rust panic di JNI thread = crash proses; error handling antara Rust/C++/Kotlin 3 lapis |
| Cocok dengan arsitektur | Ya — fitur AI seluruhnya Kotlin layer, tidak menyentuh sculpt engine C++ | Overkill untuk HTTP JSON client |

Alasan: fitur AI tidak butuh performa native; seluruh UI + JSON + storage sudah Kotlin. reqwest hanya masuk akal jika engine C++ yang perlu HTTP — bukan kasus ini.

## Kontrak
- **BYO-key**: tidak ada default baseUrl/key/model. Kosong = belum dikonfigurasi → semua entry point AI menampilkan pesan "AI not configured — set Base URL & API Key in AI Settings".
- **Storage**: `SharedPreferences` (private mode) — baseUrl, apiKey, model. Key tidak di-log, tidak di-commit, tidak tampil plaintext (password input).
- **Endpoints** (OpenAI-compatible):
  - `GET {base}/models` → list model asli (Test Connection menampilkan body asli atau error asli)
  - `POST {base}/chat/completions` `{model, messages, stream:false}` → tampilkan jawaban/error asli
- **Vision**: gambar dikirim sebagai `content` array OpenAI vision standard: `[{"type":"text","text":"..."},{"type":"image_url","image_url":{"url":"data:image/jpeg;base64,..."}}]`. Jika API tidak support, error asli API ditampilkan apa adanya. Tidak ada deteksi spekulatif capability — response body API adalah sumber kebenaran.
- **Multi-view**: tiap gambar dilabeli chip FRONT/BACK/LEFT/RIGHT/TOP (bisa diganti user). Caption otomatis `View: FRONT` dsb. disisipkan di text part bersama gambar.
- **Kompresi**: decode → scale max dimension 1024 → JPEG q80 → base64. File cache di `cacheDir/ai_views/`, tidak pernah di-commit.
- **Non-goal**: AI mesh generation (label NOT IMPLEMENTED), streaming responses.

## Test
- Unit test JVM: AiConfig save/load (via SharedPreferences mock tidak bisa di JVM — pakai interface + in-memory impl), message builder (text-only + vision payload), compression util (byte-level, via BitmapFactory tidak JVM-portable → fungsi scale di-extract pakai pure math test).
- CI: assembleDebug + testDebugUnitTest + host-tests tetap.
