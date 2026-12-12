#include "SculptOps.h"
#include "Mask.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace nomad {

static float smoothstep01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

bool SculptOps::Region::contains(const Vec3& p) const {
    if (kind == Kind::Sphere) {
        return (p - center).length() <= radius;
    }
    return p.x >= boxMin.x && p.x <= boxMax.x &&
           p.y >= boxMin.y && p.y <= boxMax.y &&
           p.z >= boxMin.z && p.z <= boxMax.z;
}

float SculptOps::Region::falloff(const Vec3& p) const {
    // Sphere: 1 di center → 0 di tepi radius.
    if (kind == Kind::Sphere) {
        float d = (p - center).length();
        if (radius <= 0.f) return 0.f;
        return smoothstep01(1.f - d / radius);
    }
    // Box: falloff radial dari center, radius efektif = half-diagonal.
    // (Per-axis membuat vertex dekat tepi satu axis pun falloff ~0 padahal dekat pusat.)
    Vec3 c = effectiveCenter();
    float r = effectiveRadius();
    if (r <= 0.f) return 0.f;
    float d = (p - c).length();
    return smoothstep01(1.f - d / r);
}

bool SculptOps::Region::intersectsMesh(const Mesh& mesh) const {
    for (size_t i = 0; i + 2 < mesh.positions.size(); i += 3) {
        Vec3 p(mesh.positions[i], mesh.positions[i+1], mesh.positions[i+2]);
        if (contains(p)) return true;
    }
    return false;
}

bool SculptOps::validate(const Op& op, std::string& err) {
    switch (op.type) {
        case Type::Smooth:
        case Type::Crease:
        case Type::Flatten:
            if (op.strength <= 0.f || op.strength > 1.f) { err = "strength out of range (0,1]"; return false; }
            break;
        case Type::Inflate:
            if (op.amount < -1.f || op.amount > 1.f || op.amount == 0.f) { err = "amount out of range [-1,1], nonzero"; return false; }
            break;
        case Type::Scale:
            if (op.factor < 0.1f || op.factor > 10.f) { err = "factor out of range [0.1,10]"; return false; }
            break;
        case Type::Mirror:
            if (op.axis < 0 || op.axis > 2) { err = "axis out of range [0,2] (0=X,1=Y,2=Z)"; return false; }
            break;
    }
    if (op.type == Type::Crease) {
        if (op.depth <= 0.f || op.depth > 1.f) { err = "depth out of range (0,1]"; return false; }
    }
    return true;
}

bool SculptOps::apply(Mesh& mesh, const Op& op, std::string& err) {
    if (!validate(op, err)) return false;
    if (!op.region.intersectsMesh(mesh)) {
        err = "region does not intersect mesh (no vertex inside selector)";
        return false;
    }
    // Mask hormat: simpan posisi awal; setelah op, vertex ter-masked di-lerp kembali
    // ke posisi awal sesuai mask factor (1 = tak berubah, 0 = full deformasi).
    std::vector<Vec3> before(mesh.vertexCount());
    bool hasMask = mesh.mask.size() >= mesh.vertexCount();
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi)
        before[vi] = Vec3(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);

    bool ok;
    switch (op.type) {
        case Type::Smooth:  ok = applySmooth(mesh, op, err); break;
        case Type::Inflate: ok = applyInflate(mesh, op, err); break;
        case Type::Scale:   ok = applyScale(mesh, op, err); break;
        case Type::Mirror:  ok = applyMirror(mesh, op, err); break;
        case Type::Crease:  ok = applyCrease(mesh, op, err); break;
        case Type::Flatten: ok = applyFlatten(mesh, op, err); break;
        default: err = "unknown op type"; return false;
    }
    if (!ok) return false;

    if (hasMask) {
        for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
            float mf = 1.f - std::clamp(mesh.mask[vi], 0.f, 1.f); // 1=full deform, 0=masked
            if (mf >= 1.f) continue;
            Vec3 after(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
            Vec3 p = before[vi].lerp(after, mf);
            mesh.positions[vi*3] = p.x;
            mesh.positions[vi*3+1] = p.y;
            mesh.positions[vi*3+2] = p.z;
        }
        mesh.recomputeNormals();
    }
    return true;
}

bool SculptOps::applySmooth(Mesh& mesh, const Op& op, std::string& err) {
    (void)err;
    // Laplacian 1-ring (sama seperti brush smooth), target = rata-rata tetangga via face adjacency.
    std::vector<Vec3> avg(mesh.vertexCount(), Vec3(0,0,0));
    std::vector<int> cnt(mesh.vertexCount(), 0);
    for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
        uint32_t a = mesh.indices[f], b = mesh.indices[f+1], c = mesh.indices[f+2];
        Vec3 pa(mesh.positions[a*3], mesh.positions[a*3+1], mesh.positions[a*3+2]);
        Vec3 pb(mesh.positions[b*3], mesh.positions[b*3+1], mesh.positions[b*3+2]);
        Vec3 pc(mesh.positions[c*3], mesh.positions[c*3+1], mesh.positions[c*3+2]);
        avg[a] += pb + pc; cnt[a] += 2;
        avg[b] += pa + pc; cnt[b] += 2;
        avg[c] += pa + pb; cnt[c] += 2;
    }
    std::vector<Vec3> newPos(mesh.vertexCount());
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        newPos[vi] = p;
        if (!cnt[vi]) continue;
        if (!op.region.contains(p)) continue;
        float w = op.region.falloff(p) * op.strength;
        if (w <= 0.f) continue;
        newPos[vi] = p.lerp(avg[vi] * (1.f / cnt[vi]), w);
    }
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        mesh.positions[vi*3] = newPos[vi].x;
        mesh.positions[vi*3+1] = newPos[vi].y;
        mesh.positions[vi*3+2] = newPos[vi].z;
    }
    mesh.recomputeNormals();
    return true;
}

bool SculptOps::applyInflate(Mesh& mesh, const Op& op, std::string& err) {
    (void)err;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float w = op.region.falloff(p);
        if (w <= 0.f) continue;
        Vec3 n(mesh.normals[vi*3], mesh.normals[vi*3+1], mesh.normals[vi*3+2]);
        p = p + n * (op.amount * w);
        mesh.positions[vi*3] = p.x;
        mesh.positions[vi*3+1] = p.y;
        mesh.positions[vi*3+2] = p.z;
    }
    mesh.recomputeNormals();
    return true;
}

bool SculptOps::applyScale(Mesh& mesh, const Op& op, std::string& err) {
    (void)err;
    Vec3 c = op.region.effectiveCenter();
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float w = op.region.falloff(p);
        if (w <= 0.f) continue;
        // Faktor efektif = lerp(1, factor, w) supaya vertex di tepi region tidak putus dari tetangga di luar.
        float f = 1.f + (op.factor - 1.f) * w;
        Vec3 q = c + (p - c) * f;
        mesh.positions[vi*3] = q.x;
        mesh.positions[vi*3+1] = q.y;
        mesh.positions[vi*3+2] = q.z;
    }
    mesh.recomputeNormals();
    return true;
}

bool SculptOps::applyMirror(Mesh& mesh, const Op& op, std::string& err) {
    // Mirror vertex dari sisi positif axis ke sisi negatif (atau sebaliknya: sisi yang lebih sedikit vertex-nya
    // dipopulate dari sisi lain — deterministik: mirror dari sisi dengan lebih banyak vertex ke sisi lawan).
    (void)err;
    int axis = op.axis;
    // Hitung berapa vertex di tiap sisi (di dalam region).
    int pos = 0, neg = 0;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float v = axis == 0 ? p.x : axis == 1 ? p.y : p.z;
        if (v > 1e-4f) ++pos; else if (v < -1e-4f) ++neg;
    }
    if (pos == 0 && neg == 0) { err = "mirror: region contains no off-axis vertices"; return false; }
    float sign = pos >= neg ? -1.f : 1.f; // sumber: sisi dengan vertex lebih banyak; tujuan: sisi lawan
    std::unordered_set<uint32_t> targets;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float v = axis == 0 ? p.x : axis == 1 ? p.y : p.z;
        bool onTargetSide = sign > 0 ? v > 1e-4f : v < -1e-4f;
        bool onSourceSide = sign > 0 ? v < -1e-4f : v > 1e-4f;
        if (onTargetSide) {
            targets.insert(vi);
        } else if (onSourceSide) {
            // cari vertex target terdekat (posisi mirrored) di dalam region
            Vec3 q = p;
            if (axis == 0) q.x = -q.x; else if (axis == 1) q.y = -q.y; else q.z = -q.z;
            uint32_t best = UINT32_MAX; float bestD = std::numeric_limits<float>::max();
            for (uint32_t tj : targets) {
                Vec3 pj(mesh.positions[tj*3], mesh.positions[tj*3+1], mesh.positions[tj*3+2]);
                float d = (pj - q).length();
                if (d < bestD) { bestD = d; best = tj; }
            }
            if (best != UINT32_MAX && bestD < 1e-3f) {
                // pasangan mirror ditemukan: tarik vertex target ke arah sumber (merge crease line)
                Vec3 pt(mesh.positions[best*3], mesh.positions[best*3+1], mesh.positions[best*3+2]);
                Vec3 moved = pt.lerp(q, 0.5f);
                mesh.positions[best*3] = moved.x;
                mesh.positions[best*3+1] = moved.y;
                mesh.positions[best*3+2] = moved.z;
                // vertex sumber ikut ke posisi sama → seam mirror
                mesh.positions[vi*3] = moved.x;
                mesh.positions[vi*3+1] = moved.y;
                mesh.positions[vi*3+2] = moved.z;
            }
            targets.erase(best);
        }
    }
    mesh.recomputeNormals();
    return true;
}

bool SculptOps::applyCrease(Mesh& mesh, const Op& op, std::string& err) {
    (void)err;
    Vec3 c = op.region.effectiveCenter();
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float w = op.region.falloff(p) * op.depth;
        if (w <= 0.f) continue;
        // Crease/pinch: tarik vertex ke arah center sepanjang komponen tangensial
        // (menajamkan: vertex bergerak ke garis crease). Komponen normal dipertahankan sebagian.
        Vec3 toCenter = c - p;
        float dist = toCenter.length();
        if (dist < 1e-6f) continue;
        Vec3 step = toCenter * (op.strength * w * 0.5f);
        p = p + step;
        mesh.positions[vi*3] = p.x;
        mesh.positions[vi*3+1] = p.y;
        mesh.positions[vi*3+2] = p.z;
    }
    mesh.recomputeNormals();
    return true;
}

bool SculptOps::applyFlatten(Mesh& mesh, const Op& op, std::string& err) {
    (void)err;
    // Bidang flatten: least-squares plane centroid + normal dari PCA sederhana via sum covarian.
    // MVP: gunakan centroid region + normal = rata-rata normal vertex region (weighted).
    Vec3 centroid(0,0,0);
    Vec3 nAvg(0,0,0);
    int cnt = 0;
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        centroid += p;
        nAvg += Vec3(mesh.normals[vi*3], mesh.normals[vi*3+1], mesh.normals[vi*3+2]);
        ++cnt;
    }
    if (!cnt) { err = "flatten: no vertices in region"; return false; }
    centroid = centroid * (1.f / cnt);
    nAvg = nAvg.normalized();
    for (uint32_t vi = 0; vi < mesh.vertexCount(); ++vi) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        if (!op.region.contains(p)) continue;
        float w = op.region.falloff(p) * op.strength;
        if (w <= 0.f) continue;
        float dist = (p - centroid).dot(nAvg);
        p = p - nAvg * (dist * w);
        mesh.positions[vi*3] = p.x;
        mesh.positions[vi*3+1] = p.y;
        mesh.positions[vi*3+2] = p.z;
    }
    mesh.recomputeNormals();
    return true;
}

} // namespace nomad
