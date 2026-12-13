# CLONE-SPEC — nomad-clone

Spec hasil reverse-engineering **Nomad Sculpt v2.12** (versionCode 201206, package `com.stephaneginier.nomad`).
Target: clone **fungsional mandiri**, bukan kopromisen kode. Semua kode original, tidak ada asset proprietary.

---

## 1. Arsitektur asli (temuan decompile)

| Aspek | Temuan |
|---|---|
| Java/Kotlin layer | Hanya shell ~5 file: `AppActivity` (GLSurfaceView host), `AppLib` JNI bridge, R. Seluruh logika di native. |
| Native | `libnomad.so` arm64-v8a, 95 MB, C++ (NDK clang 21/22, LTO+BOLT+PGO). |
| Proteksi | ScKit Shield packer (`cn.beingyi.sckit.shield1.SubApp`) + Google pairipcore → java layer terobfuskasi, JNI surface tetap terbaca via simbol. |
| Rendering | OpenGL ES (shader GLSL, blue-noise textures, matcap, PBR). Bukan bgfx/vulkan. |
| GUI | Dear ImGui (simbol `GuiButton/Checkbox/Slider/Radio/Collection/Color`, referensi sitasi imgui di binary). |
| USD | OpenUSD (pxrInternal v0.27.02) built-in untuk import/export USD/USDZ. |
| FBX | Autodesk FBX SDK (simbol FbxMesh/FbxAnimLayer dll). |
| Solver | amgcl (algebraic multigrid) untuk quadsolver/remesh. |
| Assets | `meshes/*.nom` (format project internal), matcaps PNG, bindings.json (keyboard/pen shortcuts), OpenUSD plugin schemas. |

### JNI surface `AppLib` (kontrak input/output native)
`onStartup, onSurfaceCreated, onSurfaceChanged, onDrawFrame, onPause, onResume, onPointer, onKey, onMod, onRange, onImport/onImportStart/onImportSkip, onTextField/onTextDone/onInputResult/onInputCancel, onFocusMenu, onMoveToBackground, setAssetManager, setDensity, setLocale, setDeviceName, setPathUserCustom/Default, onPathUserCustom, checkFile, historySamples, httpReceive/httpComplete, onLog, onFullVersion, setPrice`.

Pola ini dipertahankan 1:1 pada clone: **thin Android shell (Kotlin) + engine C++/Kotlin murni + JNI input event**.

### Fitur asli (dari simbol `tool.*`, `menu.*`, `base_*`, `BIND_*`)
- **Brush/sculpt (202 entri `tool.*`)**: draw/clay/clay strips, crease, blob, flatten, pinch, inflate, smooth (taubin/relax/screen), smudge, move, nudge, twist, trim, split, layer, mask, paint, project, elastic, lattice, matrix/transform, gizmo, hole, VDM (vector displacement maps), extract, lathe, shape tools (lasso/poly/curve), face groups, remesh (voxel + quad/autoremesher), decimate, multires, dynamic topology.
- **Painting**: vertex paint + texture paint (flat/triplanar, roughness/metalness/opacity), bake vertex/texture.
- **Scene**: multi-object, hierarchy, lights (directional/point/spot/environment), cameras, mirror/instantiate, booleans, primitives (box/sphere uv+cube/cylinder/cone/torus/tube/plane/icosahedron/lathe/text).
- **UI menu**: tool, stroke, falloff, symmetry, material, shading, postprocess, render, topology, voxel, quadRemesh, decimate, multires, dynamic, layers, scene, history, files, settings, primitives, shortcut bindings.
- **I/O**: NOM (project, autosave `.autosave.nom`), OBJ (+color/facegroup/archive), STL (+color), PLY, GLTF/GLB, FBX, USD/USDZ.
  - Vertex paint di-export ke OBJ sebagai ekstensi standar per-vertex: `v x y z r g b` (RGB 0..1 float)
    — backward-compatible: loader tanpa color membaca 3 angka pertama dan mengabaikan sisanya; loader 3-angka tetap valid (default putih).
- **Platform**: arm64-v8a only, min Android modern (targetSdk 37), leanback/PC/gamepad support.

---

## 2. Keputusan arsitektur clone

### Diperiksa & dipilih: **Kotlin + Custom OpenGL ES 3.x + C++ NDK (subset)**

| Opsi | Keputusan | Alasan |
|---|---|---|
| Custom OpenGL ES + NDK C++ | **PILIH** | Mirip arsitektur asli; sculpting butuh mesh editing per-vertex real-time di CPU — hanya C++ yang realistis utk 100k+ vertices. Kontrol penuh, tanpa dependency berat. |
| Filament | ❌ | Renderer-only, bukan mesh-editing lib; menambah kompleksitas tanpa membantu sculpt core. |
| WebView + three.js | ❌ | JS terlalu lambat utk sculpt loop per-frame di mesh besar; bridge input mahal; bukan jalur native. |

Struktur:
```
app/src/main/
  java/.../  → Kotlin shell: MainActivity (GLSurfaceView), JNI bridge, file picker, permissions
  cpp/       → engine C++17:
    mesh/     → halfedge-lite mesh (positions, normals, adjacency), OBJ/STL/PLY/GLB loader+writer
    sculpt/   → brush engine (raycast BVH, falloff, symmetry XY/Z, dyntopo ringan)
    render/   → GLES3 renderer: matcap + PBR-lite, grid, gizmo, outline
    ui/       → ImGui (docking) atau UI overlay Kotlin ringan utk MVP
```

CI build pakai Gradle NDK (github actions ubuntu runner, NDK tersedia) — VM lokal hanya untuk kode.

### Hard rules (dari directive, dipatuhi)
- Tidak ada fake indicator/simulasi; fitur belum jadi diberi label **NOT IMPLEMENTED** di UI.
- Tiap modul ada unit test (JVM untuk math/mesh; instrumented bila perlu) + smoke run APK via CI artifact.
- Tidak commit hasil decompile/asset proprietary; tidak ada credentials di repo.

---

## 3. Roadmap prioritas

### MVP (Fase 1–4)
1. **F1 Viewport**: GLSurfaceView + GLES3 renderer, camera orbit/pan/zoom (1-finger orbit, 2-finger pan/zoom), grid, matcap default, primitive sphere/box.
2. **F2 Sculpt dasar**: mesh CPU-side + BVH raycast, brush move/draw/inflate/flatten/smooth dengan falloff, symmetry X, undo/redo stack, dyntopo ringan (adaptive subdivision pada stroke).
3. **F3 I/O**: import OBJ/STL/PLY/GLB; export OBJ/STL/GLB; project save/load format JSON+binary (`.nomclone`).
4. **F4 UI & release**: ImGui (atau Kotlin overlay) tool bar: brush selector, radius/intensity slider, symmetry toggle, undo/redo, import/export, label NOT IMPLEMENTED utk sisanya. CI hijau + APK artifact.

### Lanjutan (Fase 5+)
- Layer sculpt, mask, face groups, vertex painting, matcap import, PBR material, lights.
- Voxel remesh penuh, quad remesh, decimate, multires, UV unwrap, texture bake.
- FBX/USD import-export, NOM compatibility (read-only spekulatif), autosave, turntable.

## 4. Test & verifikasi
- Unit test JVM: mesh data structure, loader/writer roundtrip, falloff math, undo stack.
- CI: gradle `assembleDebug` + `testDebugUnitTest`; artifact APK di-setiap push.
- Verifikasi manual: install APK artifact, smoke sculpt stroke di emulator/perangkat.
