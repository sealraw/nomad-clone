#pragma once
#include "../mesh/Mesh.h"
#include <cstddef>

namespace nomad {

// Mask per vertex: mesh.mask[v] = 0..1 (0=unmasked, 1=fully masked).
// Brush ops & SculptOps kalikan deformasi dgn (1 - mask).
// Dyntopo subdivision/collapse membawa mask vertex lama ke mid baru (rata-rata).
struct Mask {
    // Paint mask: vertex dalam region -> mask = max(mask, value) (fungsi smoothstep falloff).
    static void paint(Mesh& mesh, const Vec3& center, float radius, float value);
    // Erase: mask di region -> 0.
    static void erase(Mesh& mesh, const Vec3& center, float radius);
    static void invert(Mesh& mesh);
    static void clear(Mesh& mesh);
    static size_t countMasked(const Mesh& mesh); // vertex dgn mask > 0.5
    static bool isMasked(const Mesh& mesh, uint32_t vi) { return vi < mesh.mask.size() && mesh.mask[vi] > 0.5f; }
    // Faktor deformasi (0..1): 1 - mask (clamp).
    static float factor(const Mesh& mesh, uint32_t vi) {
        if (vi >= mesh.mask.size()) return 1.f;
        return 1.f - mesh.mask[vi] < 0.f ? 0.f : 1.f - mesh.mask[vi];
    }
};

} // namespace nomad
