#pragma once
#include <vector>
#include <cstdint>
#include "../math/Mat4.h"

namespace nomad {

// Mesh setengah-ringan: positions + normals + adjacency vertex->faces.
// MVP: index triangle mesh, rebuild adjacency pada topologi berubah (dyntopo).
struct Mesh {
    std::vector<float> positions;   // 3 per vertex
    std::vector<float> normals;     // 3 per vertex
    std::vector<uint32_t> indices;  // 3 per face
    std::vector<float> brushLast;   // debug/undo bookkeeping per vertex
    std::vector<float> mask;        // 0=unmasked 1=fully masked per vertex (dyntopo/mask)
    std::vector<float> colors;      // 3 per vertex RGB 0..1 (vertex paint; default putih)
    size_t vertexCount() const { return positions.size() / 3; }
    size_t faceCount() const { return indices.size() / 3; }

    // Incremental normals: adjacency vertex -> faces di-build sekali, lalu normal
    // hanya direcompute utk subset vertex (dyntopo sub-fase B).
    void buildVertexFaces(std::vector<std::vector<uint32_t>>& out) const;
    // Recompute normal utk vertex di `verts` (indeks vertex). Normal = area-weighted
    // cross product dari SEMUA face yang memuat vertex (bukan hanya subset).
    void recomputeNormalsFor(const std::vector<uint32_t>& verts,
                             const std::vector<std::vector<uint32_t>>& vertexFaces);

    void clear() {
        positions.clear(); normals.clear(); indices.clear(); brushLast.clear(); mask.clear(); colors.clear();
    }

    // Recompute per-vertex normals dari faces (area-weighted cross product).
    void recomputeNormals();
};

} // namespace nomad
