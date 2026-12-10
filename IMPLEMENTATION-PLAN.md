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

## Fase 2 — Sculpting dasar 🔨
- [x] Mesh CPU-side + recompute normals
- [x] Raycast Möller–Trumbore per-face (MVP; BVH saat mesh >100k tri)
- [x] Brush: draw, inflate, flatten, smooth (Laplacian 1-ring), move
- [x] Falloff smoothstep + symmetry X
- [x] Undo stack (snapshot positions, max 20)
- [ ] Stroke interpolation antar pointer-move events (gap saat drag cepat)
- [ ] Brush radius/intensity via UI slider (saat ini konstanta default)
- [ ] Gesture: pinch zoom, 2-finger pan
- Verifikasi: unit test math + smoke sculpt stroke di APK.

## Fase 3 — Import/Export mesh ⬜
- [ ] Import OBJ (ada di C++ MeshIO, belum di-expose via JNI/file picker)
- [ ] Import STL binary+ascii (ada di C++, belum expose)
- [ ] Import PLY ascii (ada di C++, belum expose)
- [ ] Export OBJ/STL (ada di C++, belum expose)
- [ ] SAF file picker Android (ACTION_OPEN_DOCUMENT / CREATE_DOCUMENT)
- [ ] GLB loader/writer
- Verifikasi: roundtrip test load→save→load byte-identical geometry di CI.

## Fase 4 — UI & release MVP ⬜
- [ ] Toolbar: brush selector, radius/intensity slider, symmetry toggle, undo
- [ ] Menu import/export
- [ ] Label NOT IMPLEMENTED untuk: layer, mask, paint, remesh, VDM, matcap import, dll.
- [ ] Release build config + signing config (local.properties, tidak di-commit)
- Verifikasi: smoke penuh di emulator: sculpt sphere → export OBJ → re-import.

## Fase 5+ — Lanjutan (lihat CLONE-SPEC §3) ⬜
Layer, mask, vertex paint, matcap, voxel remesh, quad remesh, decimate, multires, FBX/USD, autosave, dyntopo adaptif.
