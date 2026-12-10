#pragma once
#include "../mesh/Mesh.h"
#include "../math/Mat4.h"
#include <vector>
#include <cstdint>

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

    // Undo: snapshot penuh positions (MVP; fase lanjut → delta encoding)
    std::vector<std::vector<float>> undoStack;
    static constexpr size_t kMaxUndo = 20;

    void resetToPrimitive(Primitive p);
    void strokeBegin(const Vec3& hitPoint);
    void strokeMove(const Vec3& hitPoint, const Vec3& viewDir);
    void strokeEnd();
    void undo();

    // Raycast; return true + hitPoint bila kena. dir tidak perlu normalized.
    bool raycast(const Vec3& origin, const Vec3& dir, Vec3& hitPoint, Vec3& hitNormal) const;

private:
    void applyBrush(const Vec3& hitPoint, const Vec3& viewDir, float step);
    std::vector<uint32_t> collectInRadius(const Vec3& center, float r) const;
    void pushUndo();
    bool m_stroking = false;
    Vec3 m_lastHit;
};

} // namespace nomad
