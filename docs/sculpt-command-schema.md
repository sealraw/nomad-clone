# Sculpt Command Schema

Kontrak ops batch antara AI/Kotlin dan native (`SculptOps` / `applySculptOps` JNI).

## Endpoint native

| JNI method | Fungsi |
|---|---|
| `getSceneSummary(): String` | JSON `{vertexCount, faceCount, bboxMin:[x,y,z], bboxMax:[x,y,z], brush, radius, intensity, symmetryX}` |
| `snapshotMesh(): Int` | Snapshot positions → undo stack (max 20). Return buffer id ≥ 0. |
| `restoreMesh(id): Boolean` | Restore snapshot id (tidak menghapus stack). |
| `applySculptOps(batchJson): String` | Eksekusi batch. Return `{ok, results:[{op, ok, error?}], applied}` — error asli per-op. |

## Format ops dari AI

Code fence dalam jawaban AI:

````text
```sculptops
[{"type":0,"regionKind":0,"center":[0,1,0],"radius":0.5,"strength":0.8}]
```
````

Parser Kotlin `SculptCommandParser` validasi; invalid → tampil sebagai error, tidak dieksekusi.
User konfirmasi per batch (CONFIRM/REJECT) di ChatActivity; snapshot undo diambil saat CONFIRM sebelum eksekusi.

## Ops

| type | Nama | Param wajib (range, error asli di luar range) |
|---|---|---|
| 0 | Smooth | `strength` (0,1] |
| 1 | Inflate | `amount` [-1,1] nonzero |
| 2 | Scale | `factor` [0.1,10] |
| 3 | Mirror | `axis` [0,2] (0=X 1=Y 2=Z) |
| 4 | Crease | `strength` (0,1], `depth` (0,1] |
| 5 | Flatten | `strength` (0,1] |

Region selector:

- `regionKind: 0` (sphere): `center:[x,y,z]`, `radius` > 0
- `regionKind: 1` (box): `boxMin:[x,y,z]`, `boxMax:[x,y,z]`

Koordinat world-space; gunakan `bboxMin`/`bboxMax` dari `getSceneSummary`.
Region yang tidak memotong mesh → error asli `"region does not intersect mesh (no vertex inside selector)"`, op gagal, op lain tetap dieksekusi.

## Error semantics (bukan silent-ignore)

- Op tipe tak dikenal → `unknown op type`, mesh tidak berubah.
- Param di luar range → pesan range eksplisit dari `SculptOps::validate`.
- Batch JSON rusak / tidak ada array ops → `{ok:false, error:...}` dari JNI.
- Jawaban AI invalid → ditampilkan `AI ops INVALID (tidak dieksekusi): <error>` — tidak pernah dieksekusi sebagian secara senyap.
- Undo: snapshot diambil sebelum batch; satu `undo()` mengembalikan seluruh batch (snapshot = seluruh positions).

## NOT IMPLEMENTED

Fitur berikut belum ada dan sengaja TIDAK dipurapura (panggilan = error/nota eksplisit):

- AI mesh generation (buang mesh dari teks) — AI hanya memodifikasi mesh via ops di atas.
- Ops tambahan: twist, bend, noise/displace, pinch, grab-by-region, mask, layer.
- Tool-calling API native OpenAI (`tools:` field) — komunikasi via konvensi code fence, bukan function-calling.
- Undo restore langsung dari ChatActivity (undo saat ini via tombol viewport).
