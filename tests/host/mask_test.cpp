// Host test Mask: paint mask per vertex, brush & SculptOps hormati mask,
// invert/clear, dyntopo membawa mask vertex lama ke mid baru.
#include "mesh/Mesh.h"
#include "math/Mat4.h"
#include "sculpt/SculptEngine.h"
#include "sculpt/SculptOps.h"
#include "sculpt/Mask.h"
#include "SphereMesh.h"
#include <cstdio>
#include <cmath>

using namespace nomad;

static int g_fail = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("%-30s PASS\n", name); \
    else { printf("%-30s FAIL\n", name); ++g_fail; } \
} while (0)

static float maxDisp(const Mesh& a, const Mesh& b) {
    size_t n = std::min(a.positions.size(), b.positions.size());
    float d = 0.f;
    for (size_t i = 0; i < n; ++i)
        d = std::max(d, std::fabs(a.positions[i] - b.positions[i]));
    return d;
}

int main() {
    const Vec3 hit(0, 0, 1);

    // --- brush hormati mask: area termasked tidak berubah ---
    {
        SculptEngine e;
        e.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e.setSymmetryX(false);
        e.setRadius(0.4f); e.setIntensity(0.5f);
        Mask::paint(e.mesh, hit, 0.6f, 1.f);
        Mesh masked = e.mesh;
        e.setBrush(SculptEngine::Brush::Draw);
        e.strokeBegin(hit); e.strokeEnd();
        // Metric: vertex dengan mask=1 penuh (tepi falloff dikecualikan).
        float d = 0.f;
        for (uint32_t vi = 0; vi < masked.vertexCount(); ++vi) {
            Vec3 p(masked.positions[vi*3], masked.positions[vi*3+1], masked.positions[vi*3+2]);
            Vec3 q(e.mesh.positions[vi*3], e.mesh.positions[vi*3+1], e.mesh.positions[vi*3+2]);
            if (vi < masked.mask.size() && masked.mask[vi] > 0.99f)
                d = std::max(d, (p - q).length());
        }
        printf("  brush on masked (mask=1 verts): maxDisp=%.6f\n", d);
        CHECK(d < 1e-5f, "brush-respects-mask");
    }

    // --- brush di luar mask tetap bekerja ---
    {
        SculptEngine e;
        e.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e.setSymmetryX(false);
        e.setRadius(0.4f); e.setIntensity(0.5f);
        Mask::paint(e.mesh, Vec3(0, 1, 0), 0.3f, 1.f); // mask di pole, brush di +Z
        Mesh masked = e.mesh;
        e.setBrush(SculptEngine::Brush::Draw);
        e.strokeBegin(hit); e.strokeEnd();
        float d = maxDisp(masked, e.mesh);
        printf("  brush unmasked area: maxDisp=%.6f\n", d);
        CHECK(d > 0.001f, "brush-works-outside-mask");
    }

    // --- erase mask: area yang di-erase kembali sculptable ---
    {
        SculptEngine e;
        e.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e.setSymmetryX(false);
        e.setRadius(0.4f); e.setIntensity(0.5f);
        Mask::paint(e.mesh, hit, 0.6f, 1.f);
        Mask::erase(e.mesh, hit, 0.6f);
        Mesh masked = e.mesh;
        e.setBrush(SculptEngine::Brush::Draw);
        e.strokeBegin(hit); e.strokeEnd();
        float d = maxDisp(masked, e.mesh);
        CHECK(d > 0.001f, "erase-restores-sculpt");
    }

    // --- invert: masked <-> unmasked ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Mask::paint(m, hit, 0.6f, 1.f);
        size_t before = Mask::countMasked(m);
        Mask::invert(m);
        size_t after = Mask::countMasked(m);
        printf("  invert: masked %zu -> %zu (total %zu)\n", before, after, m.vertexCount());
        CHECK(before > 0 && after > 0, "invert-both-sides-nonempty");
        CHECK(before + after == m.vertexCount(), "invert-complement");
        Mask::invert(m);
        CHECK(Mask::countMasked(m) == before, "invert-twice-restores");
    }

    // --- clear: semua mask hilang ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Mask::paint(m, hit, 1.f, 1.f);
        Mask::clear(m);
        CHECK(Mask::countMasked(m) == 0, "clear-empty");
    }

    // --- mask parsial (nilai antara 0..1) mengurangi deformasi proporsional ---
    {
        SculptEngine e1, e2;
        e1.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e2.resetToPrimitive(SculptEngine::Primitive::Sphere);
        e1.setSymmetryX(false); e2.setSymmetryX(false);
        e1.setRadius(0.4f); e1.setIntensity(0.5f);
        e2.setRadius(0.4f); e2.setIntensity(0.5f);
        Mask::paint(e1.mesh, hit, 0.6f, 0.5f);  // mask parsial 0.5
        // e2 tanpa mask
        Mesh base1 = e1.mesh, base2 = e2.mesh;
        e1.setBrush(SculptEngine::Brush::Draw); e1.strokeBegin(hit); e1.strokeEnd();
        e2.setBrush(SculptEngine::Brush::Draw); e2.strokeBegin(hit); e2.strokeEnd();
        float d1 = maxDisp(base1, e1.mesh);
        float d2 = maxDisp(base2, e2.mesh);
        printf("  partial mask: disp %.5f vs no-mask %.5f\n", d1, d2);
        CHECK(d1 > 0.f && d1 < d2 * 0.7f, "partial-mask-dampens");
    }

    // --- SculptOps hormati mask (mask seluruh sphere) ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        m.mask.assign(m.vertexCount(), 1.f); // semua vertex fully masked
        Mesh before = m;
        SculptOps::Op op;
        op.type = SculptOps::Type::Inflate;
        op.amount = 0.5f;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 2.f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        float d = maxDisp(before, m);
        printf("  ops on masked: ok=%d maxDisp=%.6f\n", ok, d);
        CHECK(ok && d < 1e-5f, "ops-respect-mask");
    }

    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
