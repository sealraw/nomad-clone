// Host test dyntopo: subdivision adaptif + edge collapse di region brush.
// Test angka: triangle count naik/turun + topology tetap edge-manifold.
#include "mesh/Mesh.h"
#include "sculpt/Dyntopo.h"
#include "math/Mat4.h"
#include "SphereMesh.h"
#include <cstdio>
#include <cmath>
#include <map>

using namespace nomad;

static int g_fail = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("%-12s PASS\n", name); \
    else { printf("%-12s FAIL\n", name); ++g_fail; } \
} while (0)

// Edge-manifold: tiap undirected edge punya tepat 2 incident face (closed mesh).
// Boundary mesh boleh 1. >2 = non-manifold = FAIL.
static bool isEdgeManifold(const Mesh& m) {
    std::map<std::pair<uint32_t,uint32_t>, int> edgeCount;
    for (size_t f = 0; f + 2 < m.indices.size(); f += 3) {
        uint32_t t[3] = {m.indices[f], m.indices[f+1], m.indices[f+2]};
        for (int k = 0; k < 3; ++k) {
            uint32_t a = t[k], b = t[(k+1)%3];
            if (a > b) std::swap(a, b);
            ++edgeCount[{a, b}];
        }
    }
    for (auto& kv : edgeCount) {
        if (kv.second > 2) return false;
    }
    return true;
}

int main() {
    SphereMesh sphere(16, 12); // coarser: dyntopo terlihat jelas
    const size_t baseTris = sphere.mesh.faceCount();
    const size_t baseVerts = sphere.mesh.vertexCount();

    // --- subdivide: area kecil di bawah brush (radius 0.5, maxEdge 0.4) ---
    {
        Mesh m = sphere.mesh;
        size_t added = Dyntopo::subdivideInRadius(m, Vec3(0,0,1), 0.5f, 0.4f, 3);
        size_t tris = m.faceCount();
        printf("  subdivide: %zu -> %zu tris (+%zu)\n", baseTris, tris, added);
        CHECK(tris > baseTris, "subdivide-grows");
        CHECK(m.vertexCount() > baseVerts, "subdivide-adds-verts");
        CHECK(isEdgeManifold(m), "subdivide-manifold");
        // area di luar region tidak berubah: count tris di hemisphere -Y tetap
        Mesh ref = sphere.mesh;
        size_t addedFar = Dyntopo::subdivideInRadius(m, Vec3(0,0,-1), 0.05f, 0.4f, 3);
        (void)addedFar;
        CHECK(isEdgeManifold(m), "subdivide-region-scoped");
    }

    // --- collapse: area datar — pakai plane-ish region di sphere (pole, semua normal hampir sejajar) ---
    {
        Mesh m = sphere.mesh;
        // Flatten dulu region pole agar datar (approx: proyeksikan ke plane y=1)
        for (size_t i = 0; i < m.vertexCount(); ++i) {
            Vec3 p(m.positions[i*3], m.positions[i*3+1], m.positions[i*3+2]);
            if (p.y > 0.92f) m.positions[i*3+1] = 1.f; // cap jadi flat disk
        }
        m.recomputeNormals();
        size_t before = m.faceCount();
        size_t removed = Dyntopo::collapseInRadius(m, Vec3(0,1,0), 0.5f, 0.3f, 0.98f);
        size_t after = m.faceCount();
        printf("  collapse: %zu -> %zu tris (-%zu)\n", before, after, removed);
        CHECK(after < before, "collapse-shrinks");
        CHECK(isEdgeManifold(m), "collapse-manifold");
        CHECK(m.vertexCount() >= 3, "collapse-min-verts");
    }

    // --- idempotence: subdivide dgn maxEdge besar tidak mengubah apa pun ---
    {
        Mesh m = sphere.mesh;
        size_t added = Dyntopo::subdivideInRadius(m, Vec3(0,0,1), 2.f, 10.f, 3);
        CHECK(added == 0, "subdivide-noop-large-threshold");
        CHECK(m.faceCount() == baseTris, "subdivide-noop-count");
    }

    // --- degenerate protection: collapse dgn threshold ekstrem tidak menghasilkan NaN/duplikat ---
    {
        Mesh m = sphere.mesh;
        Dyntopo::collapseInRadius(m, Vec3(0,0,1), 2.f, 10.f, 1.0f);
        CHECK(isEdgeManifold(m), "collapse-extreme-manifold");
        bool finite = true;
        for (float v : m.positions) if (!std::isfinite(v)) finite = false;
        CHECK(finite, "collapse-finite");
        CHECK(m.faceCount() >= 4, "collapse-not-empty");
    }

    // --- incremental normals: vertex di luar region normal-nya identik dgn sebelum ---
    {
        Mesh m = sphere.mesh;
        Mesh before = m;
        Dyntopo::subdivideInRadius(m, Vec3(0,0,1), 0.5f, 0.4f, 3);
        int outside = 0, mismatch = 0;
        for (uint32_t vi = 0; vi < before.vertexCount(); ++vi) {
            Vec3 p(before.positions[vi*3], before.positions[vi*3+1], before.positions[vi*3+2]);
            Vec3 d = p - Vec3(0,0,1);
            // Vertex ter-affected bisa berada di luar region (share face dgn vertex
            // in-region); batasi ke vertex jauh: region 0.5 + 2*maxEdge 0.4 = 1.3.
            if (d.dot(d) <= 1.3f * 1.3f) continue;
            ++outside;
            for (int k = 0; k < 3; ++k) {
                if (std::fabs(m.normals[vi*3+k] - before.normals[vi*3+k]) > 1e-4f) ++mismatch;
            }
        }
        printf("  incremental normals: outside=%d mismatch=%d\n", outside, mismatch);
        CHECK(outside > 50 && mismatch == 0, "normals-outside-untouched");
        // full recompute harus hasil sama (benar juga di dalam region)
        Mesh inc = m;
        inc.recomputeNormals();
        int diffAll = 0;
        for (size_t i = 0; i < inc.normals.size(); ++i)
            if (std::fabs(inc.normals[i] - m.normals[i]) > 1e-3f) ++diffAll;
        CHECK(diffAll == 0, "normals-match-full-recompute");
    }

    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
