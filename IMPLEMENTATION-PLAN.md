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

## Fase 4 — UI & release MVP 🔨
- [x] Toolbar: brush selector (Draw/Inflate/Flatten/Smooth/Move), Undo, Import, Export OBJ/STL
- [ ] Radius/intensity slider
- [ ] Label NOT IMPLEMENTED utk: layer, mask, paint, remesh, VDM, matcap import, dll.
- [ ] Release build config + signing (local.properties, tidak di-commit)
- Verifikasi: smoke penuh: sculpt sphere → export OBJ → re-import (butuh emulator/perangkat; CI artifact tersedia).

## Fase 5+ — Lanjutan (lihat CLONE-SPEC §3) ⬜
Layer, mask, vertex paint, matcap, voxel remesh, quad remesh, decimate, multires, FBX/USD, autosave, dyntopo adaptif.
