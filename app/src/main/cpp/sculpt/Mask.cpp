#include "Mask.h"
#include <cmath>
#include <algorithm>

namespace nomad {

static float smoothstep01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void Mask::paint(Mesh& mesh, const Vec3& center, float radius, float value) {
    if (mesh.mask.size() < mesh.vertexCount())
        mesh.mask.resize(mesh.vertexCount(), 0.f);
    float r2 = radius * radius;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        Vec3 d = p - center;
        float dist2 = d.dot(d);
        if (dist2 >= r2) continue;
        float dist = std::sqrt(dist2);
        float w = smoothstep01(1.f - dist / radius); // falloff halus
        mesh.mask[vi] = std::max(mesh.mask[vi], value * w);
    }
}

void Mask::erase(Mesh& mesh, const Vec3& center, float radius) {
    if (mesh.mask.size() < mesh.vertexCount()) return; // semua unmasked
    float r2 = radius * radius;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        Vec3 d = p - center;
        if (d.dot(d) >= r2) continue;
        mesh.mask[vi] = 0.f;
    }
}

void Mask::invert(Mesh& mesh) {
    if (mesh.mask.size() < mesh.vertexCount())
        mesh.mask.resize(mesh.vertexCount(), 0.f);
    for (float& v : mesh.mask) v = 1.f - v;
}

void Mask::clear(Mesh& mesh) {
    std::fill(mesh.mask.begin(), mesh.mask.end(), 0.f);
}

size_t Mask::countMasked(const Mesh& mesh) {
    size_t n = 0;
    for (float v : mesh.mask) if (v > 0.5f) ++n;
    return n;
}

} // namespace nomad
