#pragma once
#include "../mesh/Mesh.h"

namespace nomad {

// Vertex paint: mesh.colors[v] = RGB 0..1 per vertex (default putih 1,1,1).
// Brush paint = blend proporsional (lerp dari color lama ke warna brush, falloff
// smoothstep). Dyntopo membawa color ke mid vertex (rata-rata endpoints).
struct Paint {
    // Paint dgn falloff smoothstep; opacity 0..1.
    static void brushPaint(Mesh& mesh, const Vec3& center, float radius,
                           float r, float g, float b, float opacity = 1.f);
    // Fill semua vertex dgn warna.
    static void fill(Mesh& mesh, float r, float g, float b);
};

} // namespace nomad
