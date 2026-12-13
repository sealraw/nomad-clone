#include "SculptEngine.h"
#include "Dyntopo.h"
#include "Mask.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace nomad {

static void addSpherePrimitive(Mesh& mesh, int segU = 48, int segV = 32) {
    mesh.clear();
    for (int v = 0; v <= segV; ++v) {
        float phi = float(v) / segV * 3.14159265f;
        for (int u = 0; u <= segU; ++u) {
            float theta = float(u) / segU * 2.f * 3.14159265f;
            float x = std::sin(phi) * std::cos(theta);
            float y = std::cos(phi);
            float z = std::sin(phi) * std::sin(theta);
            mesh.positions.push_back(x); mesh.positions.push_back(y); mesh.positions.push_back(z);
        }
    }
    for (int v = 0; v < segV; ++v) {
        for (int u = 0; u < segU; ++u) {
            uint32_t a = v * (segU + 1) + u, b = a + 1;
            uint32_t c = (v + 1) * (segU + 1) + u, d = c + 1;
            mesh.indices.insert(mesh.indices.end(), {a, b, c});
            mesh.indices.insert(mesh.indices.end(), {b, d, c});
        }
    }
    mesh.recomputeNormals();
}

static void addCubePrimitive(Mesh& mesh) {
    mesh.clear();
    const float s = 1.f;
    // 6 quad faces, normal keluar
    struct Face { Vec3 n, u, v; };
    Face faces[] = {
        {{1,0,0},{0,0,-1},{0,1,0}}, {{-1,0,0},{0,0,1},{0,1,0}},
        {{0,1,0},{1,0,0},{0,0,-1}}, {{0,-1,0},{1,0,0},{0,0,1}},
        {{0,0,1},{1,0,0},{0,1,0}}, {{0,0,-1},{-1,0,0},{0,1,0}},
    };
    for (const Face& f : faces) {
        Vec3 c = f.n * (s * 0.5f);
        uint32_t base = (uint32_t)mesh.vertexCount();
        Vec3 corners[4] = {
            c + f.u * (-s*0.5f) + f.v * (-s*0.5f),
            c + f.u * ( s*0.5f) + f.v * (-s*0.5f),
            c + f.u * ( s*0.5f) + f.v * ( s*0.5f),
            c + f.u * (-s*0.5f) + f.v * ( s*0.5f),
        };
        for (auto& p : corners) {
            mesh.positions.push_back(p.x); mesh.positions.push_back(p.y); mesh.positions.push_back(p.z);
        }
        mesh.indices.insert(mesh.indices.end(), {base, base+1, base+2});
        mesh.indices.insert(mesh.indices.end(), {base, base+2, base+3});
    }
    mesh.recomputeNormals();
}

static void addPlanePrimitive(Mesh& mesh, int sub = 24) {
    mesh.clear();
    const float s = 2.f;
    for (int j = 0; j <= sub; ++j)
        for (int i = 0; i <= sub; ++i) {
            float x = (float(i)/sub - 0.5f) * s;
            float z = (float(j)/sub - 0.5f) * s;
            mesh.positions.push_back(x); mesh.positions.push_back(0); mesh.positions.push_back(z);
        }
    for (int j = 0; j < sub; ++j)
        for (int i = 0; i < sub; ++i) {
            uint32_t a = j*(sub+1)+i, b = a+1, c = a+sub+1, d = c+1;
            mesh.indices.insert(mesh.indices.end(), {a, c, b});
            mesh.indices.insert(mesh.indices.end(), {b, c, d});
        }
    mesh.recomputeNormals();
}

void SculptEngine::resetToPrimitive(Primitive p) {
    switch (p) {
        case Primitive::Sphere: addSpherePrimitive(mesh); break;
        case Primitive::Cube:   addCubePrimitive(mesh); break;
        case Primitive::Plane:  addPlanePrimitive(mesh); break;
    }
    undoStack.clear();
}

void SculptEngine::pushUndo() {
    MeshSnapshot snap;
    snap.positions = mesh.positions;
    snap.indices = mesh.indices;
    snap.colors = mesh.colors;
    undoStack.push_back(std::move(snap));
    if (undoStack.size() > kMaxUndo) undoStack.erase(undoStack.begin());
}

void SculptEngine::undo() {
    if (undoStack.empty()) return;
    MeshSnapshot snap = std::move(undoStack.back());
    undoStack.pop_back();
    mesh.positions = std::move(snap.positions);
    mesh.indices = std::move(snap.indices);
    mesh.colors = std::move(snap.colors);
    mesh.recomputeNormals();
}

bool SculptEngine::restoreUndoIndex(size_t idx) {
    if (idx >= undoStack.size()) return false;
    MeshSnapshot& snap = undoStack[idx];
    mesh.positions = snap.positions;
    mesh.indices = snap.indices;
    mesh.colors = snap.colors;
    mesh.recomputeNormals();
    return true;
}

std::vector<uint32_t> SculptEngine::collectInRadius(const Vec3& center, float r) const {
    std::vector<uint32_t> out;
    float r2 = r * r;
    for (size_t i = 0; i < mesh.vertexCount(); ++i) {
        Vec3 d(mesh.positions[i*3] - center.x, mesh.positions[i*3+1] - center.y, mesh.positions[i*3+2] - center.z);
        if (d.dot(d) < r2) out.push_back((uint32_t)i);
    }
    return out;
}

static float smoothstep01(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

void SculptEngine::applyBrush(const Vec3& hit, const Vec3& viewDir, float step) {
    float r = radius;
    // Dyntopo adaptif: subdivision area bawah brush saat edge terlalu panjang utk detail;
    // collapse area datar dgn edge pendek. Threshold relatif radius brush.
    Dyntopo::subdivideInRadius(mesh, hit, r, r * 0.35f, 2);
    Dyntopo::collapseInRadius(mesh, hit, r, r * 0.12f, 0.98f);
    if (mesh.faceCount() > kBvhThreshold) invalidateBVH();
    auto verts = collectInRadius(hit, r);
    if (verts.empty()) return;
    float strength = intensity * step;

    if (brush == Brush::Smooth) {
        // Laplacian sederhana: rata-rata tetangga via faces terkait vertex
        for (uint32_t vi : verts) {
            float t = smoothstep01(1.f - std::sqrt(
                (Vec3(mesh.positions[vi*3],mesh.positions[vi*3+1],mesh.positions[vi*3+2]) - hit).dot(
                 Vec3(mesh.positions[vi*3],mesh.positions[vi*3+1],mesh.positions[vi*3+2]) - hit)) / r);
            (void)t;
        }
        // MVP smooth: average posisi 1-ring via face adjacency (dihitung on-the-fly)
        std::vector<Vec3> avg(mesh.vertexCount(), Vec3(0,0,0));
        std::vector<int> cnt(mesh.vertexCount(), 0);
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            uint32_t tri[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
            for (int k = 0; k < 3; ++k) {
                uint32_t a = tri[k], b = tri[(k+1)%3], c = tri[(k+2)%3];
                avg[a] += Vec3(mesh.positions[b*3],mesh.positions[b*3+1],mesh.positions[b*3+2]);
                avg[a] += Vec3(mesh.positions[c*3],mesh.positions[c*3+1],mesh.positions[c*3+2]);
                cnt[a] += 2;
            }
        }
        for (uint32_t vi : verts) {
            if (!cnt[vi]) continue;
            float mf = Mask::factor(mesh, vi);
            if (mf <= 0.f) continue;
            Vec3 self(mesh.positions[vi*3],mesh.positions[vi*3+1],mesh.positions[vi*3+2]);
            Vec3 target = avg[vi] * (1.f / cnt[vi]);
            float d = (self - hit).length();
            float w = smoothstep01(1.f - d / r) * strength * mf;
            Vec3 p = self.lerp(target, w);
            mesh.positions[vi*3] = p.x; mesh.positions[vi*3+1] = p.y; mesh.positions[vi*3+2] = p.z;
        }
        mesh.recomputeNormals();
        return;
    }

    for (uint32_t vi : verts) {
        Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
        float d = (p - hit).length();
        if (d >= r) continue;
        float mf = Mask::factor(mesh, vi);
        if (mf <= 0.f) continue;
        float w = smoothstep01(1.f - d / r) * strength * mf;
        Vec3 n(mesh.normals[vi*3], mesh.normals[vi*3+1], mesh.normals[vi*3+2]);
        Vec3 delta;
        switch (brush) {
            case Brush::Draw:    delta = n * (0.02f * w); break;
            case Brush::Inflate: delta = p.normalized() * (0.02f * w); break;
            case Brush::Flatten: {
                // Plane = hit point + hit normal (dari raycast stroke) → proyeksikan vertex
                // MVP: gunakan normal vertex di hit vicinity; stroke normal di-pass via viewDir hack → sederhanakan: bidang tegak lurus normal rata-rata
                Vec3 planeN(mesh.normals[vi*3], mesh.normals[vi*3+1], mesh.normals[vi*3+2]);
                float dist = (p - hit).dot(planeN);
                delta = planeN * (-dist * w * 0.5f);
                break;
            }
            case Brush::Move:    {
                Vec3 dir = viewDir.normalized();
                delta = dir * (0.02f * w); // fase lanjut: proyeksi gerakan mouse ke plane tangen
                break;
            }
            default: break;
        }
        p = p + delta;
        mesh.positions[vi*3] = p.x;
        mesh.positions[vi*3+1] = p.y;
        mesh.positions[vi*3+2] = p.z;
    }
    mesh.recomputeNormals();

    if (symmetryX) {
        // Mirror hit di -X, terapkan lagi (normal juga di-mirror di X)
        Vec3 mhit(-hit.x, hit.y, hit.z);
        auto mverts = collectInRadius(mhit, r);
        if (mverts.empty()) return;
        for (uint32_t vi : mverts) {
            float mf = Mask::factor(mesh, vi);
            if (mf <= 0.f) continue;
            Vec3 p(mesh.positions[vi*3], mesh.positions[vi*3+1], mesh.positions[vi*3+2]);
            float d = (p - mhit).length();
            if (d >= r) continue;
            float w = smoothstep01(1.f - d / r) * strength * mf;
            Vec3 n(mesh.normals[vi*3], mesh.normals[vi*3+1], mesh.normals[vi*3+2]);
            Vec3 delta = n * (0.02f * w); // mirror X: dx dibalik
            delta.x = -delta.x;
            p = p + delta;
            mesh.positions[vi*3] = p.x;
            mesh.positions[vi*3+1] = p.y;
            mesh.positions[vi*3+2] = p.z;
        }
        mesh.recomputeNormals();
    }
}

bool SculptEngine::raycast(const Vec3& origin, const Vec3& dir, Vec3& hitPoint, Vec3& hitNormal) const {
    // Mesh besar (>100k tri): BVH (tree di-build lazily + di-rebuild saat dirty).
    if (mesh.faceCount() > kBvhThreshold) {
        if (m_bvhDirty || m_bvh.faceOrder.size() != mesh.faceCount()) {
            m_bvh = BVH::build(mesh);
            m_bvhDirty = false;
        }
        return BVH::raycast(m_bvh, mesh, origin, dir, hitPoint, hitNormal, 1e-4f);
    }
    bool found = false;
    float bestT = std::numeric_limits<float>::max();
    Vec3 dn = dir.normalized();
    for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
        uint32_t i0 = mesh.indices[f], i1 = mesh.indices[f+1], i2 = mesh.indices[f+2];
        Vec3 v0(mesh.positions[i0*3], mesh.positions[i0*3+1], mesh.positions[i0*3+2]);
        Vec3 v1(mesh.positions[i1*3], mesh.positions[i1*3+1], mesh.positions[i1*3+2]);
        Vec3 v2(mesh.positions[i2*3], mesh.positions[i2*3+1], mesh.positions[i2*3+2]);
        Vec3 e1 = v1 - v0, e2 = v2 - v0;
        Vec3 pvec = dn.cross(e2);
        float det = e1.dot(pvec);
        if (std::fabs(det) < 1e-8f) continue;
        float invDet = 1.f / det;
        Vec3 tvec = origin - v0;
        float u = tvec.dot(pvec) * invDet;
        if (u < 0.f || u > 1.f) continue;
        Vec3 qvec = tvec.cross(e1);
        float v = dn.dot(qvec) * invDet;
        if (v < 0.f || u + v > 1.f) continue;
        float t = e2.dot(qvec) * invDet;
        if (t > 1e-4f && t < bestT) {
            bestT = t;
            hitPoint = origin + dn * t;
            hitNormal = e1.cross(e2).normalized();
            found = true;
        }
    }
    return found;
}

void SculptEngine::strokeBegin(const Vec3& hitPoint) {
    m_stroking = true;
    m_lastHit = hitPoint;
    pushUndo();
    applyBrush(hitPoint, Vec3(0,1,0), 1.f);
}

void SculptEngine::strokeMove(const Vec3& hitPoint, const Vec3& viewDir) {
    if (!m_stroking) return;
    // Interpolasi antar hit supaya drag cepat tidak meninggalkan gap dot-dot.
    Vec3 delta = hitPoint - m_lastHit;
    float dist = delta.length();
    float spacing = radius * 0.25f; // stamp spacing 25% radius
    if (dist <= spacing) {
        applyBrush(hitPoint, viewDir, 0.6f);
    } else {
        int steps = (int)std::ceil(dist / spacing);
        for (int i = 1; i <= steps; ++i) {
            float t = (float)i / steps;
            applyBrush(m_lastHit.lerp(hitPoint, t), viewDir, 0.6f / steps);
        }
    }
    m_lastHit = hitPoint;
}

void SculptEngine::strokeEnd() { m_stroking = false; }

} // namespace nomad
