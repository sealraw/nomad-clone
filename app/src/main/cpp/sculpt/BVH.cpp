#include "BVH.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace nomad {

static Vec3 faceCentroid(const Mesh& m, uint32_t face) {
    uint32_t i0 = m.indices[face*3], i1 = m.indices[face*3+1], i2 = m.indices[face*3+2];
    Vec3 p0(m.positions[i0*3], m.positions[i0*3+1], m.positions[i0*3+2]);
    Vec3 p1(m.positions[i1*3], m.positions[i1*3+1], m.positions[i1*3+2]);
    Vec3 p2(m.positions[i2*3], m.positions[i2*3+1], m.positions[i2*3+2]);
    return (p0 + p1 + p2) * (1.f / 3.f);
}

static void faceBounds(const Mesh& m, uint32_t face, float bmin[3], float bmax[3]) {
    uint32_t idx[3] = {m.indices[face*3], m.indices[face*3+1], m.indices[face*3+2]};
    for (int k = 0; k < 3; ++k) { bmin[k] = 1e9f; bmax[k] = -1e9f; }
    for (int k = 0; k < 3; ++k) {
        Vec3 p(m.positions[idx[k]*3], m.positions[idx[k]*3+1], m.positions[idx[k]*3+2]);
        bmin[0] = std::min(bmin[0], p.x); bmax[0] = std::max(bmax[0], p.x);
        bmin[1] = std::min(bmin[1], p.y); bmax[1] = std::max(bmax[1], p.y);
        bmin[2] = std::min(bmin[2], p.z); bmax[2] = std::max(bmax[2], p.z);
    }
}

BVH::Tree BVH::build(const Mesh& mesh) {
    Tree tree;
    tree.faceOrder.resize(mesh.faceCount());
    for (uint32_t i = 0; i < tree.faceOrder.size(); ++i) tree.faceOrder[i] = i;
    tree.nodes.reserve(mesh.faceCount() * 2);
    buildNode(tree, mesh, 0, (uint32_t)mesh.faceCount());
    return tree;
}

static void expandByFace(float bmin[3], float bmax[3], const Mesh& m, uint32_t face) {
    uint32_t idx[3] = {m.indices[face*3], m.indices[face*3+1], m.indices[face*3+2]};
    for (int k = 0; k < 3; ++k) {
        Vec3 p(m.positions[idx[k]*3], m.positions[idx[k]*3+1], m.positions[idx[k]*3+2]);
        bmin[0] = std::min(bmin[0], p.x); bmax[0] = std::max(bmax[0], p.x);
        bmin[1] = std::min(bmin[1], p.y); bmax[1] = std::max(bmax[1], p.y);
        bmin[2] = std::min(bmin[2], p.z); bmax[2] = std::max(bmax[2], p.z);
    }
}

static void mergeBounds(const float amin[3], const float amax[3],
                        float bmin[3], float bmax[3]) {
    for (int k = 0; k < 3; ++k) {
        bmin[k] = std::min(bmin[k], amin[k]);
        bmax[k] = std::max(bmax[k], amax[k]);
    }
}

void BVH::buildNode(Tree& tree, const Mesh& mesh, uint32_t start, uint32_t count) {
    uint32_t idx = (uint32_t)tree.nodes.size();
    tree.nodes.emplace_back();
    if (count <= 8) {
        float bmin[3] = {1e9f,1e9f,1e9f}, bmax[3] = {-1e9f,-1e9f,-1e9f};
        for (uint32_t i = start; i < start + count; ++i)
            expandByFace(bmin, bmax, mesh, tree.faceOrder[i]);
        auto& n = tree.nodes[idx];
        for (int k = 0; k < 3; ++k) { n.bmin[k] = bmin[k]; n.bmax[k] = bmax[k]; }
        n.start = start; n.count = count;
        return;
    }
    // Bounds centroid span -> pilih axis terpanjang.
    float cmin[3] = {1e9f,1e9f,1e9f}, cmax[3] = {-1e9f,-1e9f,-1e9f};
    for (uint32_t i = start; i < start + count; ++i) {
        Vec3 c = faceCentroid(mesh, tree.faceOrder[i]);
        cmin[0] = std::min(cmin[0], c.x); cmax[0] = std::max(cmax[0], c.x);
        cmin[1] = std::min(cmin[1], c.y); cmax[1] = std::max(cmax[1], c.y);
        cmin[2] = std::min(cmin[2], c.z); cmax[2] = std::max(cmax[2], c.z);
    }
    int axis = 0;
    float span0 = cmax[0]-cmin[0], span1 = cmax[1]-cmin[1], span2 = cmax[2]-cmin[2];
    if (span1 >= span0 && span1 >= span2) axis = 1;
    else if (span2 >= span0 && span2 >= span1) axis = 2;
    float mid = (cmin[axis] + cmax[axis]) * 0.5f;

    // In-place partition benar: dua pointer (L cari kanan, R cari kiri).
    uint32_t L = start, R = start + count - 1;
    auto coord = [&](uint32_t face) -> float {
        Vec3 c = faceCentroid(mesh, face);
        return axis == 0 ? c.x : axis == 1 ? c.y : c.z;
    };
    while (L < R) {
        while (L < R && coord(tree.faceOrder[L]) <= mid) ++L;
        while (L < R && coord(tree.faceOrder[R]) > mid) --R;
        if (L < R) { std::swap(tree.faceOrder[L], tree.faceOrder[R]); }
    }
    uint32_t midIdx = L;
    // Edge cases: semua kiri atau semua kanan -> split half paksa.
    if (midIdx == start || midIdx == start + count) midIdx = start + count / 2;

    // Child index = nodes.size() SEBELUM buildNode masing-masing.
    uint32_t leftIdx = (uint32_t)tree.nodes.size();
    buildNode(tree, mesh, start, midIdx - start);
    uint32_t rightIdx = (uint32_t)tree.nodes.size();
    buildNode(tree, mesh, midIdx, start + count - midIdx);
    // NOTE: tree.nodes[idx] by-value copy setelah rekursi (reference bisa dangling
    // karena emplace_back children merealokasi vector).
    BVH::Tree::Node node;
    float bmin[3] = {1e9f,1e9f,1e9f}, bmax[3] = {-1e9f,-1e9f,-1e9f};
    mergeBounds(tree.nodes[leftIdx].bmin, tree.nodes[leftIdx].bmax, bmin, bmax);
    mergeBounds(tree.nodes[rightIdx].bmin, tree.nodes[rightIdx].bmax, bmin, bmax);
    for (int k = 0; k < 3; ++k) { node.bmin[k] = bmin[k]; node.bmax[k] = bmax[k]; }
    node.left = leftIdx;
    node.right = rightIdx;
    node.count = 0;
    node.start = 0;
    tree.nodes[idx] = node;
}

bool BVH::rayAABB(const float bmin[3], const float bmax[3],
                  const Vec3& o, const Vec3& invD) {
    float t0 = 0.f, t1 = std::numeric_limits<float>::max();
    float ox[3] = {o.x, o.y, o.z}, ix[3] = {invD.x, invD.y, invD.z};
    for (int k = 0; k < 3; ++k) {
        float bv0 = ix[k] * (bmin[k] - ox[k]);
        float bv1 = ix[k] * (bmax[k] - ox[k]);
        t0 = std::max(t0, std::min(bv0, bv1));
        t1 = std::min(t1, std::max(bv0, bv1));
        if (t1 < t0) return false;
    }
    return true;
}

bool BVH::rayNode(const Tree& tree, const Mesh& mesh, uint32_t nodeIdx,
                  const Vec3& o, const Vec3& dn, float minT,
                  float& bestT, Vec3& hitPoint, Vec3& hitNormal) {
    const auto& node = tree.nodes[nodeIdx];
    Vec3 invD(1.f / dn.x, 1.f / dn.y, 1.f / dn.z);
    if (!rayAABB(node.bmin, node.bmax, o, invD)) return false;
    bool hit = false;
    if (node.count > 0) {
        for (uint32_t i = node.start; i < node.start + node.count; ++i) {
            uint32_t f = tree.faceOrder[i];
            uint32_t i0 = mesh.indices[f*3], i1 = mesh.indices[f*3+1], i2 = mesh.indices[f*3+2];
            Vec3 v0(mesh.positions[i0*3], mesh.positions[i0*3+1], mesh.positions[i0*3+2]);
            Vec3 v1(mesh.positions[i1*3], mesh.positions[i1*3+1], mesh.positions[i1*3+2]);
            Vec3 v2(mesh.positions[i2*3], mesh.positions[i2*3+1], mesh.positions[i2*3+2]);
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
            if (t > minT && t < bestT) {
                bestT = t;
                hitPoint = o + dn * t;
                hitNormal = e1.cross(e2).normalized();
                hit = true;
            }
        }
        return hit;
    }
    // Traverse child lebih dekat dulu.
    hit |= rayNode(tree, mesh, node.left, o, dn, minT, bestT, hitPoint, hitNormal);
    hit |= rayNode(tree, mesh, node.right, o, dn, minT, bestT, hitPoint, hitNormal);
    return hit;
}

bool BVH::raycast(const Tree& tree, const Mesh& mesh, const Vec3& origin, const Vec3& dir,
                  Vec3& hitPoint, Vec3& hitNormal, float minT) {
    if (mesh.faceCount() == 0) return false;
    float bestT = std::numeric_limits<float>::max();
    return rayNode(tree, mesh, 0, origin, dir.normalized(), minT, bestT, hitPoint, hitNormal);
}

} // namespace nomad
