// Host test BVH raycast: hasil identik dgn brute force + performa terukur pada mesh besar.
#include "mesh/Mesh.h"
#include "math/Mat4.h"
#include "sculpt/BVH.h"
#include "sculpt/Dyntopo.h"
#include "SphereMesh.h"
#include <cstdio>
#include <chrono>
#include <cmath>
#include <random>

using namespace nomad;

static int g_fail = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("%-28s PASS\n", name); \
    else { printf("%-28s FAIL\n", name); ++g_fail; } \
} while (0)

// Brute force raycast referensi (sama dgn SculptEngine::raycast lama).
static bool raycastBrute(const Mesh& m, const Vec3& o, const Vec3& d, Vec3& hit, Vec3& n) {
    bool found = false;
    float bestT = std::numeric_limits<float>::max();
    Vec3 dn = d.normalized();
    for (size_t f = 0; f + 2 < m.indices.size(); f += 3) {
        uint32_t i0 = m.indices[f], i1 = m.indices[f+1], i2 = m.indices[f+2];
        Vec3 v0(m.positions[i0*3], m.positions[i0*3+1], m.positions[i0*3+2]);
        Vec3 v1(m.positions[i1*3], m.positions[i1*3+1], m.positions[i1*3+2]);
        Vec3 v2(m.positions[i2*3], m.positions[i2*3+1], m.positions[i2*3+2]);
        Vec3 e1 = v1 - v0, e2 = v2 - v0;
        Vec3 pvec = dn.cross(e2);
        float det = e1.dot(pvec);
        if (std::fabs(det) < 1e-8f) continue;
        float invDet = 1.f / det;
        Vec3 tvec = o - v0;
        float u = tvec.dot(pvec) * invDet;
        if (u < 0.f || u > 1.f) continue;
        Vec3 qvec = tvec.cross(e1);
        float v = dn.dot(qvec) * invDet;
        if (v < 0.f || u + v > 1.f) continue;
        float t = e2.dot(qvec) * invDet;
        if (t > 1e-4f && t < bestT) {
            bestT = t; hit = o + dn * t; n = e1.cross(e2).normalized(); found = true;
        }
    }
    return found;
}

int main() {
    // Mesh besar: subdivide menyeluruh dgn threshold < edge (~0.08).
    Mesh mesh = SphereMesh(48, 32).mesh;
    for (int i = 0; i < 5; ++i) {
        Dyntopo::subdivideInRadius(mesh, Vec3(0,1,0), 2.f, 0.08f, 1);
        Dyntopo::subdivideInRadius(mesh, Vec3(0,-1,0), 2.f, 0.08f, 1);
        Dyntopo::subdivideInRadius(mesh, Vec3(1,0,0), 2.f, 0.08f, 1);
        Dyntopo::subdivideInRadius(mesh, Vec3(0,0,1), 2.f, 0.08f, 1);
        Dyntopo::subdivideInRadius(mesh, Vec3(0,0,-1), 2.f, 0.08f, 1);
    }
    printf("  mesh: %zu verts, %zu tris\n", mesh.vertexCount(), mesh.faceCount());
    BVH::Tree tree = BVH::build(mesh);

    // Identitas hasil: 64 ray acak ke sphere dari luar.
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> dist(-1.5f, 1.5f);
    int agreeHit = 0, agreeMiss = 0, totalHit = 0;
    for (int i = 0; i < 64; ++i) {
        Vec3 o(dist(rng), dist(rng), dist(rng) + 3.f);
        Vec3 d = Vec3(0,0,0) - o;
        Vec3 h1, h2, n1, n2;
        bool b1 = raycastBrute(mesh, o, d, h1, n1);
        bool b2 = BVH::raycast(tree, mesh, o, d, h2, n2, 1e-4f);
        if (b1) ++totalHit;
        if (b1 != b2) continue;
        if (!b1) { ++agreeMiss; continue; }
        // hit point harus sama (toleransi float)
        if ((h1 - h2).length() < 1e-3f) ++agreeHit;
    }
    printf("  rays: totalHit=%d agreeHit=%d agreeMiss=%d\n", totalHit, agreeHit, agreeMiss);
    CHECK(totalHit >= 40, "bvh-test-has-hits");
    CHECK(agreeHit == totalHit, "bvh-hits-identical");
    CHECK(agreeMiss + agreeHit == 64, "bvh-all-rays-agree");

    // Performa: 256 rays, BVH vs brute force (chrono). BVH harus >= 10x lebih cepat.
    {
        double tBrute = 0, tBvh = 0;
        int N = 256;
        {
            auto t0 = std::chrono::steady_clock::now();
            float sink = 0.f;
            for (int i = 0; i < N; ++i) {
                float fx = (float)i / N * 2.f - 1.f;
                Vec3 o(fx, 1.5f, 1.5f), h, n;
                if (raycastBrute(mesh, o, Vec3(0,-1,-1), h, n)) sink += h.y;
            }
            if (sink == 12345.678f) printf(" ");
            auto t1 = std::chrono::steady_clock::now();
            tBrute = std::chrono::duration<double, std::milli>(t1 - t0).count();
        }
        {
            auto t0 = std::chrono::steady_clock::now();
            float sink = 0.f;
            for (int i = 0; i < N; ++i) {
                float fx = (float)i / N * 2.f - 1.f;
                Vec3 o(fx, 1.5f, 1.5f), h, n;
                if (BVH::raycast(tree, mesh, o, Vec3(0,-1,-1), h, n, 1e-4f)) sink += h.y;
            }
            if (sink == 12345.678f) printf(" ");
            auto t1 = std::chrono::steady_clock::now();
            tBvh = std::chrono::duration<double, std::milli>(t1 - t0).count();
        }
        printf("  perf: brute %.1f ms, bvh %.1f ms (%zu tris, %d rays) speedup %.1fx\n",
               tBrute, tBvh, mesh.faceCount(), N, tBrute / tBvh);
        CHECK(tBvh * 10.f < tBrute, "bvh-10x-faster");
    }

    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
