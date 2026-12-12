# IMPLEMENTATION-PLAN — nomad-clone

Status riil per fase. Update tiap fase selesai (commit bersama kode).
Legend: ✅ selesai + terverifikasi · 🔨 in progress · ⬜ belum mulai · ⛔ blocked (lihat STUCK.md)

## Fase 1 — Viewport 3D ✅
- [x] Gradle project (Kotlin 2.0, AGP 8.5.2, NDK via CMake 3.22.1)
- [x] GLSurfaceView EGL3 + GLES3 renderer (mesh shader matcap-lite + grid shader)
- [x] Orbit camera spherical (theta/phi/dist), screen-ray untuk picking
- [x] Primitive sphere sebagai kanvas awal
- [x] CI: build-android.yml (temurin 21, assembleDebug, unit test, APK artifact)
- Verifikasi: CI hijau + APK artifact ter-download dan bisa di-install.
## Fase 2 — Sculpting dasar ✅
- [x] Mesh CPU-side + recompute normals
- [x] Raycast Möller–Trumbore per-face (MVP; BVH saat mesh >100k tri)
- [x] Brush: draw, inflate, flatten, smooth (Laplacian 1-ring), move
- [x] Falloff smoothstep + symmetry X
- [x] Undo stack (snapshot positions, max 20)
- [x] Stroke interpolation antar pointer-move events (spacing 25% radius)
- [ ] Brush radius/intensity via UI slider (saat ini konstanta default)
- [ ] Gesture: pinch zoom, 2-finger pan (2-finger orbit sudah jalan)
- Verifikasi: CI hijau + syntax check semua translation unit C++ + unit test kontrak JNI.

## Fase 3 — Import/Export mesh ✅
- [x] Import OBJ (MeshIO C++ + JNI importMesh + SAF picker, auto-detect ekstensi)
- [x] Import STL binary+ascii (idem)
- [x] Import PLY ascii (idem)
- [x] Export OBJ/STL (JNI exportMesh + SAF CREATE_DOCUMENT, stream via cache)
- [ ] GLB loader/writer
- Verifikasi: host-side roundtrip test tests/host/run.sh (OBJ identity, STL expand-per-face, quad fan triangulation, error path) — ALL PASS di CI job `host-tests`.
- Verifikasi: unit test math + smoke sculpt stroke di APK.

## Fase 4 — UI & release MVP ✅
- [x] Toolbar: brush selector (Draw/Inflate/Flatten/Smooth/Move), Undo, Import, Export OBJ/STL
- [x] Radius/intensity slider — setRadius/setIntensity dipakai nyata di applyBrush (host test dispSum 0.0165 vs 0.4276; intensity disp 0.001 vs 0.030)
- [x] Gesture: pinch zoom (onPinch→zoomDelta) + 2-finger pan (midpoint delta→panDelta); 1 jari orbit/stroke, transisi 2→1 re-anchor surviving pointer tanpa camera jump
- [x] Menu "More": Layers/Masking/Vertex Paint/Remesh/Decimate/Multires/VDM/Matcap/FBX-USD — tiap item tappable → dialog "NOT IMPLEMENTED" eksplisit
- [x] Release build: minify off, signing via GitHub Secrets (NOMAD_KEYSTORE_B64/NOMAD_KEYSTORE_PASS), CI job release + apksigner verify
- Verifikasi: assembleDebug + assembleRelease + apksigner verify (v2 scheme) PASS lokal; CI job release jalan di push main.

## Fase 5+ — Lanjutan (lihat CLONE-SPEC §3) ⬜
Layer, mask, vertex paint, matcap, voxel remesh, quad remesh, decimate, multires, FBX/USD, autosave, dyntopo adaptif, tool-calling API native OpenAI (`tools:`), undo-restore dari ChatActivity.


## Fase 6 — AI Chat Assistant (BYO-key) ✅
- [x] Keputusan HTTP stack: Kotlin OkHttp 4.12 (bukan reqwest-JNI) — docs/2026-12-11-ai-chat-design.md
- [x] AiConfig + SharedPrefs store (BYO-key, no default baked, key hidden di toString/logging)
- [x] AiSettingsActivity: Base URL / API Key / Model, Test Connection (GET /v1/models, tampil hasil/error asli), Save
- [x] ChatActivity: message list + input + send, POST /v1/chat/completions stream=false, jawaban/error asli
- [x] Vision multi-view: attach hingga 5 gambar, chip label FRONT/BACK/LEFT/RIGHT/TOP (tap ganti), caption otomatis "View: X"
- [x] Image compress: max dim 1024, JPEG q80, base64 data URL (OpenAI vision format)
- [x] Guard: belum dikonfigurasi → "AI not configured — set Base URL & API Key in AI Settings"; tombol AI Chat disabled
- [x] NOT IMPLEMENTED label: AI mesh generation (AI hanya memberi instruksi sculpting manual)
- Verifikasi: unit test AiConfig/ChatPayload/ImageCompressor (config roundtrip, key hidden, vision payload struktur, scale factor) di CI testDebugUnitTest.
- BYO-key note: tidak ada credential di repo/log; cleartext diizinkan untuk API lokal (omniroute Termux http://127.0.0.1).

## Fase 7 — Sculpt command layer + AI tool-calling ✅
- [x] C++ SculptOps: smooth/inflate/scale/mirror/crease/flatten per region (sphere/box), falloff smoothstep, validate + error asli (docs/sculpt-command-schema.md)
- [x] JNI executor nyata di native: applySculptOps (batch JSON → validasi → eksekusi per-op, result {ok,results,applied}), getSceneSummary, snapshotMesh/restoreMesh (undo index)
- [x] SculptCommandParser Kotlin: blok ```sculptops dari AI → batch ternormalisasi; invalid → error eksplisit, tidak pernah dieksekusi senyap
- [x] ChatActivity tool-calling: system prompt kontrak ops + scene summary live; CONFIRM/REJECT per batch; snapshot vertex otomatis sebelum eksekusi (undo via viewport)
- [x] AI context: ringkasan scene (vertex/face/bbox/brush/symmetry) di system prompt; tombol Send Viewport Screenshot opsional (glReadPixels native → JPEG → reference view VIEWPORT)
- [x] Op belum-jadi = error asli ("unknown op type" dsb.), bukan silent-ignore; AI mesh generation = NOT IMPLEMENTED
- Verifikasi: unit test SculptCommandParserTest (12) + NativeContractTest + host sculpt_ops_test (incl. invalid-type) — ALL PASS; APK assembleDebug OK.

## Fase 8 — Dyntopo adaptif 🔨 (sub-fase A selesai: CPU-side)
- [x] Subdivision adaptif manifold-safe: edge > maxEdgeLen (relatif radius brush) di bawah brush di-split 1→4 midpoint, fixpoint per pass; aturan anti-T-junction (edge displit jika ≥1 face penggunanya aktif); fan legal menjaga edge tetangga ≤2 faces
- [x] Edge collapse area datar: edge < minEdgeLen + kedua face coplanar (dot normal ≥ threshold) → midpoint, face degenerate + duplikat dihapus, manifold terjaga
- [x] Wire ke applyBrush: subdivide(maxEdge=r*0.35) + collapse(minEdge=r*0.12, flat 0.98) tiap stamp
- [x] Undo snapshot topologi penuh (positions + indices) — dyntopo mengubah vertex/face count; restoreUndoIndex ikut indices
- [x] Host test angka: dyntopo_test (subdivide 384→416 tris, collapse 384→352, manifold OK, noop threshold, finite, not-empty) + sculpt_engine_test (stroke 3072→3348 tris manifold, undo restore tris/verts/posisi, radius/intensity numerik)
- [ ] Sub-fase B (belum): BVH/spatial accel utk mesh besar, bounds tree, GPU upload incremental, quality-based edge split (bukan sekadar length)
NOT IMPLEMENTED (dyntopo): GPU compute, quadtree patches, vertex colors carry-over.
