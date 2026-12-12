#pragma once
#include "../mesh/Mesh.h"
#include <cstdint>
#include <cstddef>

namespace nomad {

// Dyntopo sub-fase A (CPU-side): adaptive triangulation di region brush.
// - subdivideInRadius: split edge > maxEdgeLen (1->4 via midpoint), fixpoint max maxPasses.
// - collapseInRadius: collapse edge < minEdgeLen hanya jika area lokal datar
//   (dot normal kedua face >= flatThreshold), jaga edge-manifold.
// GPU/quadtree/bounds-tree = NOT IMPLEMENTED (fase lanjut).
struct Dyntopo {

    // Split edges > maxEdgeLen yang mengenai region (min salah satu endpoint di region).
    // Return jumlah face baru (3x jumlah edge split). Tidak mengubah posisi vertex lama.
    static size_t subdivideInRadius(Mesh& mesh, const Vec3& center, float regionRadius,
                                    float maxEdgeLen, int maxPasses = 3);

    // Collapse edges < minEdgeLen di region, hanya bila kedua face di edge hampir coplanar.
    // Return jumlah face terhapus.
    static size_t collapseInRadius(Mesh& mesh, const Vec3& center, float regionRadius,
                                   float minEdgeLen, float flatThreshold = 0.999f);

    // Edge-manifold check (unit test & debug): tiap edge <= 2 incident faces.
    static bool isEdgeManifold(const Mesh& mesh);
};

} // namespace nomad
