# MASTER-PROMPT — nomad-clone

Konteks untuk agent/editor yang mengerjakan repo ini. Baca berurutan.

## Sumber kebenaran
1. `CLONE-SPEC.md` — hasil reverse-engineering Nomad Sculpt v2.12 + keputusan arsitektur. Jangan melanggar tanpa alasan terdokumentasi.
2. `IMPLEMENTATION-PLAN.md` — fase implementasi + status riil per fase.
3. `.agent-directive.md` — hard rules user (jika ada di workspace).

## Prinsip non-negotiable
- **Real implementation only.** Tidak ada fake indicators, simulated stats, tombol mati, hardcoded success.
- Fitur belum jadi → tampilkan "NOT IMPLEMENTED" di UI/logging; jangan mock.
- Evidence-based: setiap module punya test + verifikasi yang benar-benar dijalankan.
- **Tidak ada** asset proprietary Nomad Sculpt / hasil decompile di repo ini.
- Tidak ada credentials di repo.

## Arsitektur (terkunci, lihat CLONE-SPEC §2)
- Kotlin shell (Activity, GLSurfaceView, JNI bridge) — `app/src/main/java/com/nomadclone/app/`
- C++17 engine — `app/src/main/cpp/`:
  - `math/Mat4.h` — Vec3 + Mat4 column-major (tanpa dependensi eksternal)
  - `mesh/` — Mesh (positions/normals/indices), MeshIO (OBJ/STL/PLY)
  - `sculpt/` — SculptEngine: primitive, raycast (Möller–Trumbore), brush falloff, symmetry X, undo
  - `render/` — GLES3 renderer + orbit Camera
- JNI contract: satu method per lifecycle/touch event, nama `Java_com_nomadclone_app_NativeLib_*`. Tambah method native = tambah `external fun` di `NativeLib` + implementasi di `nomad_jni.cpp`.

## Konvensi
- C++17, tanpa STL allocation di hot loop render (`uploadMesh` per-frame hanya saat stroke aktif).
- Error IO selalu return `false` + isi `err` string; tidak ada silent fallback.
- Touch: 1 pointer = sculpt stroke, 2 pointer = orbit (MVP). Fase lanjut: zoom/pan gesture, brush selector.
- CI: GitHub Actions `build-android.yml` — gradle assembleDebug + testDebugUnitTest, APK artifact.
- JANGAN build gradle/NDK di VM lokal developer (RAM terbatas); verifikasi via CI.

## Cara menambah fitur (contoh: brush baru)
1. Tambah enum value di `SculptEngine::Brush` + logika di `applyBrush`.
2. Expose selector via JNI (`setBrush(Int)`) + UI Kotlin.
3. Unit test perilaku math (falloff, displacement) di JVM bila murni math; sisanya via CI build + smoke APK.
4. Update `IMPLEMENTATION-PLAN.md`.
