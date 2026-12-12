// Host test SculptEngine: bukti numerik slider radius/intensity benar-benar dipakai brush,
// dyntopo aktif saat stroke, dan undo mengembalikan topologi + posisi.
#include "sculpt/SculptEngine.h"
#include "sculpt/Dyntopo.h"
#include "SphereMesh.h"
#include <cstdio>
#include <cmath>

using namespace nomad;

static int g_fail = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("%-28s PASS\n", name); \
    else { printf("%-28s FAIL\n", name); ++g_fail; } \
} while (0)

static float maxDisplacement(const Mesh& a, const Mesh& b) {
    if (a.positions.size() > b.positions.size()) return maxDisplacement(b, a);
    // common prefix: dyntopo bisa menambah vertex; bandingkan vertex indeks sama
    float d = 0.f;
    for (size_t i = 0; i < a.positions.size(); ++i)
        d = std::max(d, std::fabs(a.positions[i] - b.positions[i]));
    return d;
}

int main() {
    const Vec3 hit(0, 0, 1); // top sphere

    // --- radius: stroke kecil dgn radius beda → vertex terdeformasi beda signifikan ---
    {
        SculptEngine e1, e2;
        e1.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e2.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e1.setBrush(SculptEngine::Brush::Draw);
        e2.setBrush(SculptEngine::Brush::Draw);
        e1.setSymmetryX(false); e2.setSymmetryX(false);
        e1.setRadius(0.15f); e1.setIntensity(0.5f);
        e2.setRadius(0.75f); e2.setIntensity(0.5f);
        e1.strokeBegin(hit); e1.strokeEnd();
        e2.strokeBegin(hit); e2.strokeEnd();
        // Metric: total displacement semua vertex (indeks sama = vertex asli; mid dyntopo
        // = rata-rata tetangga, kontribusinya kecil dan tetap proporsional dgn area).
        Mesh base = SphereMesh(48, 32).mesh;
        float sum1 = 0.f, sum2 = 0.f;
        for (size_t i = 0; i < e1.mesh.vertexCount() && i < base.vertexCount(); ++i) {
            Vec3 p(e1.mesh.positions[i*3], e1.mesh.positions[i*3+1], e1.mesh.positions[i*3+2]);
            Vec3 q(base.positions[i*3], base.positions[i*3+1], base.positions[i*3+2]);
            sum1 += (p - q).length();
            Vec3 p2(e2.mesh.positions[i*3], e2.mesh.positions[i*3+1], e2.mesh.positions[i*3+2]);
            sum2 += (p2 - q).length();
        }
        printf("  radius 0.15 -> dispSum %.4f; 0.75 -> %.4f\n", sum1, sum2);
        CHECK(sum2 > sum1 * 1.5f, "radius-larger-displacement");
    }

    // --- intensity: radius sama, intensity beda → displacement beda signifikan ---
    {
        SculptEngine e1, e2;
        e1.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e2.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e1.setBrush(SculptEngine::Brush::Draw);
        e2.setBrush(SculptEngine::Brush::Draw);
        e1.setSymmetryX(false); e2.setSymmetryX(false);
        e1.setRadius(0.4f); e1.setIntensity(0.05f);
        e2.setRadius(0.4f); e2.setIntensity(1.5f);
        e1.strokeBegin(hit); e1.strokeEnd();
        e2.strokeBegin(hit); e2.strokeEnd();
        Mesh base = SphereMesh(48, 32).mesh;
        float d1 = maxDisplacement(base, e1.mesh);
        float d2 = maxDisplacement(base, e2.mesh);
        printf("  intensity 0.05 -> disp %.5f; 1.5 -> disp %.5f\n", d1, d2);
        CHECK(d2 > d1 * 2.f, "intensity-scales-displacement");
    }

    // --- dyntopo aktif saat stroke: tri count naik dgn brush besar & maxEdge rendah ---
    {
        SculptEngine e;
        e.resetToPrimitive(SculptEngine::Primitive::Sphere);
        size_t tris0 = e.mesh.faceCount();
        e.setBrush(SculptEngine::Brush::Draw);
        e.setSymmetryX(false);
        e.setRadius(0.35f); e.setIntensity(0.5f);
        e.strokeBegin(hit);
        e.strokeMove(Vec3(0.2f, 0.1f, 0.97f), Vec3(0, 0, 1));
        e.strokeMove(Vec3(-0.2f, 0.1f, 0.97f), Vec3(0, 0, 1));
        e.strokeEnd();
        size_t tris1 = e.mesh.faceCount();
        printf("  dyntopo stroke: %zu -> %zu tris\n", tris0, tris1);
        CHECK(tris1 > tris0, "stroke-subdivides");
        CHECK(Dyntopo::isEdgeManifold(e.mesh), "stroke-manifold");
    }

    // --- undo mengembalikan topologi + posisi setelah dyntopo stroke ---
    {
        SculptEngine e;
        e.resetToPrimitive(SculptEngine::Primitive::Sphere);
        size_t verts0 = e.mesh.vertexCount();
        size_t tris0 = e.mesh.faceCount();
        Mesh base = e.mesh;
        e.setBrush(SculptEngine::Brush::Draw);
        e.setSymmetryX(false);
        e.setRadius(0.35f); e.setIntensity(0.5f);
        e.strokeBegin(hit);
        e.strokeMove(Vec3(0.2f, 0.1f, 0.97f), Vec3(0, 0, 1));
        e.strokeEnd();
        size_t tris1 = e.mesh.faceCount();
        e.undo();
        CHECK(e.mesh.faceCount() == tris0, "undo-restores-tris");
        CHECK(e.mesh.vertexCount() == verts0, "undo-restores-verts");
        float d = maxDisplacement(base, e.mesh);
        CHECK(d < 1e-5f, "undo-restores-positions");
        (void)tris1;
    }

    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
