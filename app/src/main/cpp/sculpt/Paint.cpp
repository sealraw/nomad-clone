#include "Paint.h"
#include <cmath>
#include <algorithm>

namespace nomad {

static float smoothstep01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void Paint::brushPaint(Mesh& mesh, const Vec3& center, float radius,
                       float r, float g, float b, float opacity) {
    if (mesh.colors.size() < mesh.vertexCount() * 3)
        mesh.colors.resize(mesh.vertexCount() * 3, 1.f); // default putih
    float r2 = radius * radius;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        Vec3 d = p - center;
        float dist2 = d.dot(d);
        if (dist2 >= r2) continue;
        float dist = std::sqrt(dist2);
        float w = smoothstep01(1.f - dist / radius) * opacity;
        if (w <= 0.f) continue;
        float cr = mesh.colors[vi*3], cg = mesh.colors[vi*3+1], cb = mesh.colors[vi*3+2];
        mesh.colors[vi*3]     = cr + (r - cr) * w;
        mesh.colors[vi*3+1]   = cg + (g - cg) * w;
        mesh.colors[vi*3+2]   = cb + (b - cb) * w;
    }
}

void Paint::fill(Mesh& mesh, float r, float g, float b) {
    mesh.colors.assign(mesh.vertexCount() * 3, 0.f);
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        mesh.colors[vi*3] = r;
        mesh.colors[vi*3+1] = g;
        mesh.colors[vi*3+2] = b;
    }
}

} // namespace nomad
