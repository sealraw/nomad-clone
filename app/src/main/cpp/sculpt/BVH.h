#pragma once
#include "../mesh/Mesh.h"
#include <cstdint>
#include <cstddef>
#include <vector>

namespace nomad {

// BVH raycast sub-fase B: median-split AABB tree di atas face indices.
// Build O(n log n) SEKALI; query O(log n) rata-rata. Caller rebuild tree saat
// topologi berubah (dyntopo stroke); mesh <100k tri boleh brute force linear.
struct BVH {

    struct Tree {
        struct Node {
            float bmin[3], bmax[3];
            uint32_t start = 0, count = 0; // range face di leaf (count>0), internal: children
            uint32_t left = 0, right = 0;
        };
        std::vector<Node> nodes;
        std::vector<uint32_t> faceOrder; // permutation face index
    };

    // Build tree SEKALI (topologi berubah = rebuild). Query pakai tree.
    static Tree build(const Mesh& mesh);

    // Raycast terdekat (Möller–Trumbore per leaf) dgn tree hasil build().
    // minT: batas minimum t (toleransi epsilon, mis. 1e-4).
    static bool raycast(const Tree& tree, const Mesh& mesh, const Vec3& origin, const Vec3& dir,
                        Vec3& hitPoint, Vec3& hitNormal, float minT = 1e-4f);

private:
    static void buildNode(Tree& tree, const Mesh& mesh, uint32_t start, uint32_t count);
    static bool rayNode(const Tree& tree, const Mesh& mesh, uint32_t nodeIdx,
                        const Vec3& o, const Vec3& dn, float minT,
                        float& bestT, Vec3& hitPoint, Vec3& hitNormal);
    static bool rayAABB(const float bmin[3], const float bmax[3],
                        const Vec3& o, const Vec3& invD);
};

} // namespace nomad
