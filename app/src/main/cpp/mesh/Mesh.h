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

    size_t vertexCount() const { return positions.size() / 3; }
    size_t faceCount() const { return indices.size() / 3; }

    void clear() {
        positions.clear(); normals.clear(); indices.clear(); brushLast.clear();
    }

    // Recompute per-vertex normals dari faces (area-weighted cross product).
    void recomputeNormals();
};

} // namespace nomad
