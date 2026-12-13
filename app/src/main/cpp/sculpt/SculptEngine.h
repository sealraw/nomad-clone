#pragma once
#include "../mesh/Mesh.h"
#include "BVH.h"
#include <vector>
#include <cstdint>
#include <algorithm>
#include <cmath>

namespace nomad {

// Brush engine MVP: raycast ke mesh (BVH sederhana / brute force per-face utk mesh <100k tri),
// falloff smoothstep, displacement sepanjang normal, symmetry X, undo snapshot.
struct SculptEngine {
    enum class Primitive { Sphere, Cube, Plane };
    enum class Brush { Draw, Inflate, Flatten, Smooth, Move };

    Mesh mesh;
    Brush brush = Brush::Draw;
    float radius = 0.35f;    // fraksi bounding sphere
    float intensity = 0.5f;  // 0..1
    bool symmetryX = true;

    // Undo: snapshot positions + indices (dyntopo mengubah topologi, bukan hanya posisi).
    struct MeshSnapshot {
        std::vector<float> positions;
        std::vector<uint32_t> indices;
        std::vector<float> colors;
    };
    std::vector<MeshSnapshot> undoStack;
    static constexpr size_t kMaxUndo = 20;

    void resetToPrimitive(Primitive p);
    // Stroke: interpolasi otomatis antar hit point (mencegah gap saat drag cepat).
    void strokeBegin(const Vec3& hitPoint);
    void strokeMove(const Vec3& hitPoint, const Vec3& viewDir);
    void strokeEnd();
    void undo();
    // Sculpt command layer (AI/UI batch): snapshot/restore positions eksplisit.
    void pushUndoPublic() { pushUndo(); }
    bool restoreUndoIndex(size_t idx);

    void setBrush(Brush b) { brush = b; }
    void setRadius(float r) { radius = std::clamp(r, 0.02f, 2.f); }
    void setIntensity(float i) { intensity = std::clamp(i, 0.01f, 2.f); }
    void setSymmetryX(bool s) { symmetryX = s; }

    // Raycast; return true + hitPoint bila kena. dir tidak perlu normalized.
    // Mesh >100k tri pakai BVH (tree di-rebuild saat topologi berubah via invalidateBVH).
    bool raycast(const Vec3& origin, const Vec3& dir, Vec3& hitPoint, Vec3& hitNormal) const;
    // Paksa rebuild BVH di raycast berikutnya (panggil setelah topologi berubah).
    void invalidateBVH() const { m_bvhDirty = true; }

private:
    void applyBrush(const Vec3& hitPoint, const Vec3& viewDir, float step);
    std::vector<uint32_t> collectInRadius(const Vec3& center, float r) const;
    void pushUndo();
    bool m_stroking = false;
    Vec3 m_lastHit;
    // BVH cache (mutable: build lazily di raycast const).
    mutable BVH::Tree m_bvh;
    mutable bool m_bvhDirty = true;
    static constexpr size_t kBvhThreshold = 100000;
};

} // namespace nomad
