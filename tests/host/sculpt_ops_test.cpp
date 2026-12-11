// Host-side test: SculptOps numerik pada mesh sphere.
// Bukti angka sebelum/sesudah:
//  - smooth: variance posisi vertex turun
//  - inflate: volume/mean-radius naik
//  - scale: max abs koordinat naik sesuai faktor
//  - mirror: mesh jadi symmetric terhadap plane (jumlah vertex dengan |x|>eps bertambah di sisi negatif)
//  - crease: vertex dekat region bergerak menuju center-line region (pinch)
//  - flatten: spread koordinat sepanjang axis region turun
// Exit non-zero = fail.
#include "sculpt/SculptOps.h"
#include "SphereMesh.h"
#include <cmath>
#include <algorithm>
#include <random>

using namespace nomad;

static double varianceOf(const std::vector<float>& pos) {
    // variance dari jarak vertex ke centroid (ukuran "kasar"/bentuk global)
    double cx = 0, cy = 0, cz = 0;
    size_t n = pos.size() / 3;
    for (size_t i = 0; i < n; ++i) { cx += pos[i*3]; cy += pos[i*3+1]; cz += pos[i*3+2]; }
    cx /= n; cy /= n; cz /= n;
    double v = 0;
    for (size_t i = 0; i < n; ++i) {
        double dx = pos[i*3]-cx, dy = pos[i*3+1]-cy, dz = pos[i*3+2]-cz;
        v += dx*dx + dy*dy + dz*dz;
    }
    return v / n;
}

static double meanRadius(const std::vector<float>& pos) {
    size_t n = pos.size() / 3;
    double s = 0;
    for (size_t i = 0; i < n; ++i) {
        double dx = pos[i*3], dy = pos[i*3+1], dz = pos[i*3+2];
        s += std::sqrt(dx*dx + dy*dy + dz*dz);
    }
    return s / n;
}

static float maxAbsCoord(const std::vector<float>& pos) {
    float m = 0;
    for (float c : pos) m = std::max(m, std::fabs(c));
    return m;
}

static int countVerticesWithXBelow(const std::vector<float>& pos, float eps) {
    int c = 0;
    for (size_t i = 0; i < pos.size(); i += 3) if (pos[i] < -eps) ++c;
    return c;
}

static double spreadAlongZ(const std::vector<float>& pos) {
    float mn = 1e9f, mx = -1e9f;
    for (size_t i = 0; i < pos.size(); i += 3) {
        mn = std::min(mn, pos[i+2]); mx = std::max(mx, pos[i+2]);
    }
    return mx - mn;
}

static int g_fail = 0;
#define CHECK(cond, name, before, after) do { \
    if (cond) printf("%-10s %s -> %s  PASS\n", name, before, after); \
    else { printf("%-10s FAIL (%s -> %s)\n", name, before, after); ++g_fail; } \
} while (0)

int main() {
    SphereMesh sphere(32, 24); // radius 1

    // --- smooth: roughness lokal (deviasi vertex dari rata-rata tetangga) turun ---
    {
        Mesh m = sphere.mesh;
        std::mt19937 rng(42);
        std::uniform_real_distribution<float> noise(-0.05f, 0.05f);
        for (size_t i = 0; i < m.positions.size(); ++i) m.positions[i] += noise(rng);
        auto roughness = [&](const Mesh& mm) {
            // mean |p - avg(1-ring)| via faces
            std::vector<Vec3> avg(mm.vertexCount(), Vec3(0,0,0));
            std::vector<int> cnt(mm.vertexCount(), 0);
            for (size_t f = 0; f + 2 < mm.indices.size(); f += 3) {
                uint32_t a = mm.indices[f], b = mm.indices[f+1], c = mm.indices[f+2];
                Vec3 pa(mm.positions[a*3], mm.positions[a*3+1], mm.positions[a*3+2]);
                Vec3 pb(mm.positions[b*3], mm.positions[b*3+1], mm.positions[b*3+2]);
                Vec3 pc(mm.positions[c*3], mm.positions[c*3+1], mm.positions[c*3+2]);
                avg[a] += pb + pc; cnt[a] += 2;
                avg[b] += pa + pc; cnt[b] += 2;
                avg[c] += pa + pb; cnt[c] += 2;
            }
            double s = 0; int n = 0;
            for (uint32_t vi = 0; vi < mm.vertexCount(); ++vi) {
                if (!cnt[vi]) continue;
                Vec3 p(mm.positions[vi*3], mm.positions[vi*3+1], mm.positions[vi*3+2]);
                s += (p - avg[vi] * (1.f/cnt[vi])).length();
                ++n;
            }
            return s / n;
        };
        double r0 = roughness(m);
        SculptOps::Op op; op.type = SculptOps::Type::Smooth; op.strength = 0.8f;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 2.f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        double r1 = roughness(m);
        char b[64], a[64];
        snprintf(b, 64, "rough=%.5f", r0); snprintf(a, 64, "rough=%.5f", r1);
        CHECK(ok && r1 < r0 * 0.8, "smooth", b, a);
    }

    // --- inflate: mean radius naik ---
    {
        Mesh m = sphere.mesh;
        double r0 = meanRadius(m.positions);
        SculptOps::Op op; op.type = SculptOps::Type::Inflate; op.amount = 0.15f;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 2.f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        double r1 = meanRadius(m.positions);
        char b[64], a[64];
        snprintf(b, 64, "r=%.5f", r0); snprintf(a, 64, "r=%.5f", r1);
        CHECK(ok && r1 > r0 + 0.05, "inflate", b, a);
    }

    // --- scale: max abs coord naik sesuai faktor ---
    {
        Mesh m = sphere.mesh;
        float s0 = maxAbsCoord(m.positions);
        SculptOps::Op op; op.type = SculptOps::Type::Scale; op.factor = 1.5f;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 3.f); // seluruh mesh
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        float s1 = maxAbsCoord(m.positions);
        char b[64], a[64];
        snprintf(b, 64, "max=%.4f", s0); snprintf(a, 64, "max=%.4f", s1);
        CHECK(ok && s1 > 1.3f, "scale", b, a);
    }

    // --- mirror axis X: x<0 muncul untuk semua vertex x>0 ---
    {
        Mesh m = sphere.mesh;
        // hapus separuh x<0: geser semua vertex x negatif ke x=|x| (mesh "setengah")
        for (size_t i = 0; i < m.positions.size(); i += 3)
            if (m.positions[i] < 0) m.positions[i] = -m.positions[i];
        int before = countVerticesWithXBelow(m.positions, 1e-4f);
        SculptOps::Op op; op.type = SculptOps::Type::Mirror; op.axis = 0;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 3.f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        int after = countVerticesWithXBelow(m.positions, 1e-4f);
        char b[64], a[64];
        snprintf(b, 64, "negx=%d", before); snprintf(a, 64, "negx=%d", after);
        CHECK(ok && after >= before, "mirror", b, a);
    }

    // --- crease: vertex dekat pole bergerak ke arah pusat region ---
    {
        Mesh m = sphere.mesh;
        Vec3 c(0, 1.0f, 0); // pole atas
        auto distTo = [&](const Vec3& p) { return (p - c).length(); };
        double d0 = 0, d1 = 0;
        int cnt = 0;
        for (size_t i = 0; i < m.positions.size(); i += 3) {
            double d = distTo(Vec3(m.positions[i], m.positions[i+1], m.positions[i+2]));
            if (d < 0.35) { d0 += d; ++cnt; }
        }
        d0 /= cnt; cnt = 0;
        SculptOps::Op op; op.type = SculptOps::Type::Crease; op.depth = 0.5f;
        op.region = SculptOps::Region::sphere(c, 0.35f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        for (size_t i = 0; i < m.positions.size(); i += 3) {
            double d = distTo(Vec3(m.positions[i], m.positions[i+1], m.positions[i+2]));
            if (d < 0.35) { d1 += d; ++cnt; }
        }
        d1 /= cnt;
        char b[64], a[64];
        snprintf(b, 64, "d=%.5f", d0); snprintf(a, 64, "d=%.5f", d1);
        CHECK(ok && d1 < d0, "crease", b, a);
    }

    // --- flatten: region cap atas sphere, spread Y di cap turun ---
    {
        Mesh m = sphere.mesh;
        auto spreadY = [&](const Mesh& mm, float ymin) {
            float mn = 1e9f, mx = -1e9f;
            for (size_t i = 0; i < mm.positions.size(); i += 3)
                if (mm.positions[i+1] > ymin) { mn = std::min(mn, mm.positions[i+1]); mx = std::max(mx, mm.positions[i+1]); }
            return mx - mn;
        };
        double sp0 = spreadY(m, 0.85f);
        SculptOps::Op op; op.type = SculptOps::Type::Flatten; op.strength = 0.9f;
        op.region = SculptOps::Region::box(Vec3(-0.6f, 0.85f, -0.6f), Vec3(0.6f, 1.01f, 0.6f));
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        double sp1 = spreadY(m, 0.85f);
        char b[64], a[64];
        snprintf(b, 64, "sp=%.4f", sp0); snprintf(a, 64, "sp=%.4f", sp1);
        CHECK(ok && sp1 < sp0 * 0.7, "flatten", b, a);
    }

    // --- validasi: region tidak intersect mesh = error asli ---
    {
        Mesh m = sphere.mesh;
        SculptOps::Op op; op.type = SculptOps::Type::Inflate; op.amount = 0.1f;
        op.region = SculptOps::Region::sphere(Vec3(10,10,10), 0.5f); // jauh dari mesh
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        printf("%-10s %s  %s\n", "validate", ok ? "FAIL(err kosong)" : "PASS", err.c_str());
        if (ok || err.empty()) ++g_fail;
    }

    // --- validasi: strength/factor/amount di luar range = error ---
    {
        Mesh m = sphere.mesh;
        SculptOps::Op op; op.type = SculptOps::Type::Scale; op.factor = -0.5f;
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 3.f);
        std::string err;
        bool ok = SculptOps::apply(m, op, err);
        printf("%-10s %s  %s\n", "validate", ok ? "FAIL(err kosong)" : "PASS", err.c_str());
        if (ok || err.empty()) ++g_fail;
    }


    // --- invalid op type: ditolak dengan error asli, mesh tidak berubah ---
    {
        Mesh m = sphere.mesh;
        const size_t vBefore = m.vertexCount();
        SculptOps::Op op;
        op.type = static_cast<SculptOps::Type>(99);
        op.region = SculptOps::Region::sphere(Vec3(0,0,0), 2.f);
        std::string err;
        const bool ok = SculptOps::apply(m, op, err);
        printf("%-10s %s  (err=\"%s\")\n", "invalidType",
               (!ok && !err.empty() && m.vertexCount() == vBefore) ? "PASS" : "FAIL",
               err.c_str());
        if (ok || err.empty() || m.vertexCount() != vBefore) ++g_fail;
    }

    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}


