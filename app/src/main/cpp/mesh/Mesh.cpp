#include "Mesh.h"
#include <algorithm>
#include <vector>

namespace nomad {

void Mesh::recomputeNormals() {
    normals.assign(positions.size(), 0.f);
    for (size_t f = 0; f + 2 < indices.size(); f += 3) {
        uint32_t i0 = indices[f], i1 = indices[f + 1], i2 = indices[f + 2];
        Vec3 p0(positions[i0 * 3], positions[i0 * 3 + 1], positions[i0 * 3 + 2]);
        Vec3 p1(positions[i1 * 3], positions[i1 * 3 + 1], positions[i1 * 3 + 2]);
        Vec3 p2(positions[i2 * 3], positions[i2 * 3 + 1], positions[i2 * 3 + 2]);
        Vec3 n = (p1 - p0).cross(p2 - p0); // area-weighted
        for (uint32_t idx : {i0, i1, i2}) {
            normals[idx * 3]     += n.x;
            normals[idx * 3 + 1] += n.y;
            normals[idx * 3 + 2] += n.z;
        }
    }
    for (size_t i = 0; i < vertexCount(); ++i) {
        Vec3 n(normals[i * 3], normals[i * 3 + 1], normals[i * 3 + 2]);
        n = n.normalized();
        normals[i * 3] = n.x;
        normals[i * 3 + 1] = n.y;
        normals[i * 3 + 2] = n.z;
    }
}

} // namespace nomad
