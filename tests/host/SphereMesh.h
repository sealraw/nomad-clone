// Test-only helper: sphere mesh generatif untuk host test
// (replika addSpherePrimitive dari SculptEngine.cpp, radius 1).
#pragma once
#include "mesh/Mesh.h"
#include <cmath>

namespace nomad {

struct SphereMesh {
    Mesh mesh;
    SphereMesh(int segU = 32, int segV = 24) {
        mesh.clear();
        for (int v = 0; v <= segV; ++v) {
            float phi = float(M_PI) * v / segV;
            for (int u = 0; u <= segU; ++u) {
                float theta = 2.f * float(M_PI) * u / segU;
                mesh.positions.push_back(std::sin(phi) * std::cos(theta));
                mesh.positions.push_back(std::cos(phi));
                mesh.positions.push_back(std::sin(phi) * std::sin(theta));
            }
        }
        for (int v = 0; v < segV; ++v) {
            for (int u = 0; u < segU; ++u) {
                uint32_t a = v * (segU + 1) + u, b = a + 1;
                uint32_t c = a + segU + 1, d = c + 1;
                mesh.indices.insert(mesh.indices.end(), {a, b, c});
                mesh.indices.insert(mesh.indices.end(), {b, d, c});
            }
        }
        mesh.recomputeNormals();
    }
};

} // namespace nomad
