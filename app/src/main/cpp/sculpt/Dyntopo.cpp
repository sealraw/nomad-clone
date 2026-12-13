#include "Dyntopo.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace nomad {

static float edgeLen(const Mesh& m, uint32_t a, uint32_t b) {
    Vec3 pa(m.positions[a*3], m.positions[a*3+1], m.positions[a*3+2]);
    Vec3 pb(m.positions[b*3], m.positions[b*3+1], m.positions[b*3+2]);
    return (pb - pa).length();
}

static bool inRegion(const Mesh& m, uint32_t v, const Vec3& c, float r) {
    Vec3 p(m.positions[v*3], m.positions[v*3+1], m.positions[v*3+2]);
    Vec3 d = p - c;
    return d.dot(d) <= r * r;
}

// ---- Subdivision: midpoint split manifold-safe, iterasi fixpoint per pass ----
size_t Dyntopo::subdivideInRadius(Mesh& mesh, const Vec3& center, float regionRadius,
                                  float maxEdgeLen, int maxPasses) {
    size_t addedFaces = 0;
    for (int pass = 0; pass < maxPasses; ++pass) {
        // Face aktif = minimal satu vertex di region.
        std::vector<bool> active(mesh.faceCount(), false);
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            for (int k = 0; k < 3; ++k) {
                if (inRegion(mesh, mesh.indices[f + k], center, regionRadius)) {
                    active[f / 3] = true;
                    break;
                }
            }
        }
        // Edge di-split jika len > maxEdgeLen DAN minimal satu face penggunanya aktif.
        // (Anti T-junction: face yang di-split via vertex aktif memecah semua edge
        //  panjangnya sehingga face tetangga yang share edge ikut konsisten.)
        std::set<std::pair<uint32_t,uint32_t>> toSplit;
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            if (!active[f / 3]) continue;
            uint32_t t[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
            for (int k = 0; k < 3; ++k) {
                uint32_t a = t[k], b = t[(k+1)%3];
                if (edgeLen(mesh, a, b) > maxEdgeLen)
                    toSplit.insert({std::min(a,b), std::max(a,b)});
            }
        }
        if (toSplit.empty()) break;

        // Midpoint vertex per edge yang di-split.
        std::unordered_map<uint64_t, uint32_t> midOf;
        for (auto& e : toSplit) {
            uint32_t a = e.first, b = e.second;
            Vec3 pa(mesh.positions[a*3], mesh.positions[a*3+1], mesh.positions[a*3+2]);
            Vec3 pb(mesh.positions[b*3], mesh.positions[b*3+1], mesh.positions[b*3+2]);
            Vec3 mid = (pa + pb) * 0.5f;
            uint32_t midIdx = (uint32_t)mesh.vertexCount();
            mesh.positions.push_back(mid.x);
            mesh.positions.push_back(mid.y);
            mesh.positions.push_back(mid.z);
            mesh.normals.push_back(0); mesh.normals.push_back(0); mesh.normals.push_back(0);
            mesh.brushLast.push_back(0);
            // Mask carry: mid = rata-rata mask endpoints (resize mask bila perlu).
            if (mesh.mask.size() >= mesh.vertexCount() - 1) {
                float ma = a < mesh.mask.size() ? mesh.mask[a] : 0.f;
                float mb = b < mesh.mask.size() ? mesh.mask[b] : 0.f;
                mesh.mask.push_back((ma + mb) * 0.5f);
            }
            // Color carry: mid = rata-rata warna endpoints (resize colors bila perlu).
            if (mesh.colors.size() >= mesh.vertexCount() * 3 - 3) {
                float ca[3] = {1.f, 1.f, 1.f}, cb2[3] = {1.f, 1.f, 1.f};
                if (a * 3 + 2 < mesh.colors.size()) {
                    ca[0] = mesh.colors[a*3]; ca[1] = mesh.colors[a*3+1]; ca[2] = mesh.colors[a*3+2];
                }
                if (b * 3 + 2 < mesh.colors.size()) {
                    cb2[0] = mesh.colors[b*3]; cb2[1] = mesh.colors[b*3+1]; cb2[2] = mesh.colors[b*3+2];
                }
                mesh.colors.push_back((ca[0] + cb2[0]) * 0.5f);
                mesh.colors.push_back((ca[1] + cb2[1]) * 0.5f);
                mesh.colors.push_back((ca[2] + cb2[2]) * 0.5f);
            }
            midOf[((uint64_t)a << 32) | (uint64_t)b] = midIdx;
        }

        // Rebuild indices. Invariant manifold: edge asli yang di-share dengan face
        // tetangga TIDAK di-split dipakai max 1x dalam face ini.
        // Snapshot indices lama utk incremental normals (vertex ketiga face terganti).
        std::vector<uint32_t> oldIndices = mesh.indices;
        std::vector<uint32_t> newIndices;
        newIndices.reserve(mesh.indices.size() * 2);
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            uint32_t v[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
            uint32_t m[3];
            int nMid = 0;
            for (int k = 0; k < 3; ++k) {
                uint32_t a = v[k], b = v[(k+1)%3];
                uint64_t key = ((uint64_t)std::min(a,b) << 32) | (uint64_t)std::max(a,b);
                auto it = midOf.find(key);
                m[k] = it != midOf.end() ? it->second : UINT32_MAX;
                if (m[k] != UINT32_MAX) ++nMid;
            }
            if (nMid == 0) {
                newIndices.insert(newIndices.end(), v, v + 3);
                continue;
            }
            addedFaces += nMid; // 1->2 (+1), 2->3 (+2), 3->4 (+3)
            if (nMid == 3) {
                newIndices.insert(newIndices.end(), {v[0], m[0], m[2]});
                newIndices.insert(newIndices.end(), {m[0], v[1], m[1]});
                newIndices.insert(newIndices.end(), {m[2], m[1], v[2]});
                newIndices.insert(newIndices.end(), {m[0], m[1], m[2]});
            } else if (nMid == 2) {
                // Pasangan mid adjacent; fan dari mid pertama (3 tri), diagonal legal.
                int i = (m[0] != UINT32_MAX && m[1] != UINT32_MAX) ? 0
                      : (m[1] != UINT32_MAX && m[2] != UINT32_MAX) ? 1 : 2;
                uint32_t mi = m[i], mj = m[(i+1)%3];
                uint32_t vj = v[(i+1)%3], vk = v[(i+2)%3];
                newIndices.insert(newIndices.end(), {mi, vj, mj});
                newIndices.insert(newIndices.end(), {mi, mj, vk});
                newIndices.insert(newIndices.end(), {mi, vk, v[i]});
            } else {
                // 1 mid: quad, fan dari mid (2 tri).
                int i = m[0] != UINT32_MAX ? 0 : (m[1] != UINT32_MAX ? 1 : 2);
                uint32_t mi = m[i];
                uint32_t vj = v[(i+1)%3], vk = v[(i+2)%3];
                newIndices.insert(newIndices.end(), {mi, vj, vk});
                newIndices.insert(newIndices.end(), {mi, vk, v[i]});
            }
        }
        mesh.indices = std::move(newIndices);
        // Incremental normals: hanya vertex yang menyentuh face berubah.
        std::vector<std::vector<uint32_t>> vf;
        mesh.buildVertexFaces(vf);
        std::vector<uint32_t> touched;
        touched.reserve(mesh.vertexCount());
        // Vertex ter-affected = endpoint edge split + vertex ketiga face yang
        // berisi edge tsb (face lama diganti, adjacency normal-nya berubah).
        // Face lama dgn edge (a,b): iterate face asli sebelum rebuild.
        // (Kita ambil dari face face lama yang disimpan saat scanning.)
        std::unordered_set<uint32_t> affected;
        for (auto& kv : midOf) {
            affected.insert((uint32_t)(kv.first >> 32));
            affected.insert((uint32_t)(kv.first & 0xffffffffu));
            affected.insert(kv.second);
        }
        // Vertex ketiga: face lama yang memuat edge split -> semua vertexnya affected.
        for (size_t f = 0; f + 2 < oldIndices.size(); f += 3) {
            uint32_t t[3] = {oldIndices[f], oldIndices[f+1], oldIndices[f+2]};
            bool anySplit = false;
            for (int k = 0; k < 3; ++k) {
                uint32_t a = t[k], b = t[(k+1)%3];
                uint64_t key = ((uint64_t)std::min(a,b) << 32) | (uint64_t)std::max(a,b);
                if (midOf.count(key)) { anySplit = true; break; }
            }
            if (anySplit) {
                for (int k = 0; k < 3; ++k) affected.insert(t[k]);
            }
        }
        for (uint32_t vi : affected) {
            if (vi < vf.size()) touched.push_back(vi);
        }
        mesh.recomputeNormalsFor(touched, vf);
    }
    return addedFaces;
}

// ---- Collapse: edge pendek di area datar -> midpoint, hapus degenerate faces ----
size_t Dyntopo::collapseInRadius(Mesh& mesh, const Vec3& center, float regionRadius,
                                 float minEdgeLen, float flatThreshold) {
    size_t removedFaces = 0;
    for (int pass = 0; pass < 8; ++pass) {
        // Incident face per edge untuk cek coplanar + manifold.
        std::map<std::pair<uint32_t,uint32_t>, std::vector<size_t>> edgeFaces;
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            uint32_t t[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
            for (int k = 0; k < 3; ++k) {
                uint32_t a = t[k], b = t[(k+1)%3];
                edgeFaces[{std::min(a,b), std::max(a,b)}].push_back(f / 3);
            }
        }

        // Kandidat collapse: edge < minEdgeLen, 2 faces, keduanya coplanar, endpoints di region.
        // Satu pass = satu batch non-adjacent (hindari konflik).
        std::set<std::pair<uint32_t,uint32_t>> batch;
        std::unordered_set<uint32_t> usedVerts;
        for (auto& kv : edgeFaces) {
            uint32_t a = kv.first.first, b = kv.first.second;
            if (kv.second.size() != 2) continue; // hanya interior edge
            if (!inRegion(mesh, a, center, regionRadius) &&
                !inRegion(mesh, b, center, regionRadius)) continue;
            if (edgeLen(mesh, a, b) >= minEdgeLen) continue;
            if (usedVerts.count(a) || usedVerts.count(b)) continue;

            // Coplanar check: normal kedua face.
            auto faceNormal = [&](size_t face) {
                uint32_t i0 = mesh.indices[face*3], i1 = mesh.indices[face*3+1], i2 = mesh.indices[face*3+2];
                Vec3 p0(mesh.positions[i0*3], mesh.positions[i0*3+1], mesh.positions[i0*3+2]);
                Vec3 p1(mesh.positions[i1*3], mesh.positions[i1*3+1], mesh.positions[i1*3+2]);
                Vec3 p2(mesh.positions[i2*3], mesh.positions[i2*3+1], mesh.positions[i2*3+2]);
                return (p1 - p0).cross(p2 - p0).normalized();
            };
            Vec3 n0 = faceNormal(kv.second[0]);
            Vec3 n1 = faceNormal(kv.second[1]);
            if (n0.dot(n1) < flatThreshold) continue;

            batch.insert({a, b});
            usedVerts.insert(a); usedVerts.insert(b);
        }
        if (batch.empty()) break;

        // Eksekusi: collapse a->midpoint (kedua vertex jadi 1 di mid, hapus vertex b
        // dengan mapping, hapus faces degenerate (yang memuat a & b keduanya)).
        std::unordered_map<uint32_t, uint32_t> remap;
        for (auto& e : batch) {
            uint32_t a = e.first, b = e.second;
            Vec3 pa(mesh.positions[a*3], mesh.positions[a*3+1], mesh.positions[a*3+2]);
            Vec3 pb(mesh.positions[b*3], mesh.positions[b*3+1], mesh.positions[b*3+2]);
            Vec3 mid = (pa + pb) * 0.5f;
            uint32_t midIdx = (uint32_t)mesh.vertexCount();
            mesh.positions.push_back(mid.x);
            mesh.positions.push_back(mid.y);
            mesh.positions.push_back(mid.z);
            mesh.normals.push_back(0); mesh.normals.push_back(0); mesh.normals.push_back(0);
            mesh.brushLast.push_back(0);
            if (mesh.mask.size() >= mesh.vertexCount() - 1) {
                float ma = a < mesh.mask.size() ? mesh.mask[a] : 0.f;
                float mb = b < mesh.mask.size() ? mesh.mask[b] : 0.f;
                mesh.mask.push_back((ma + mb) * 0.5f);
            }
            // Color carry: mid = rata-rata warna endpoints (resize colors bila perlu).
            if (mesh.colors.size() >= mesh.vertexCount() * 3 - 3) {
                float ca[3] = {1.f, 1.f, 1.f}, cb2[3] = {1.f, 1.f, 1.f};
                if (a * 3 + 2 < mesh.colors.size()) {
                    ca[0] = mesh.colors[a*3]; ca[1] = mesh.colors[a*3+1]; ca[2] = mesh.colors[a*3+2];
                }
                if (b * 3 + 2 < mesh.colors.size()) {
                    cb2[0] = mesh.colors[b*3]; cb2[1] = mesh.colors[b*3+1]; cb2[2] = mesh.colors[b*3+2];
                }
                mesh.colors.push_back((ca[0] + cb2[0]) * 0.5f);
                mesh.colors.push_back((ca[1] + cb2[1]) * 0.5f);
                mesh.colors.push_back((ca[2] + cb2[2]) * 0.5f);
            }
            remap[a] = midIdx;
            remap[b] = midIdx;
        }

        std::vector<uint32_t> newIndices;
        newIndices.reserve(mesh.indices.size());
        std::unordered_set<uint64_t> seenFaces;
        for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
            uint32_t tri[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
            for (auto& v : tri) {
                auto it = remap.find(v);
                if (it != remap.end()) v = it->second;
            }
            if (tri[0] == tri[1] || tri[1] == tri[2] || tri[0] == tri[2]) {
                ++removedFaces; // degenerate: dua vertex collapse jadi satu
                continue;
            }
            // Face duplikat setelah collapse → sisakan satu (hindari non-manifold).
            uint32_t s0 = std::min(tri[0], std::min(tri[1], tri[2]));
            uint32_t s2 = std::max(tri[0], std::max(tri[1], tri[2]));
            uint32_t s1 = tri[0] + tri[1] + tri[2] - s0 - s2;
            uint64_t key = ((uint64_t)s0 << 42) | ((uint64_t)s1 << 21) | (uint64_t)s2;
            if (!seenFaces.insert(key).second) {
                ++removedFaces;
                continue;
            }
            newIndices.insert(newIndices.end(), tri, tri + 3);
        }
        mesh.indices = std::move(newIndices);
        mesh.recomputeNormals();
    }
    return removedFaces;
}

bool Dyntopo::isEdgeManifold(const Mesh& mesh) {
    std::map<std::pair<uint32_t,uint32_t>, int> edgeCount;
    for (size_t f = 0; f + 2 < mesh.indices.size(); f += 3) {
        uint32_t t[3] = {mesh.indices[f], mesh.indices[f+1], mesh.indices[f+2]};
        for (int k = 0; k < 3; ++k) {
            uint32_t a = t[k], b = t[(k+1)%3];
            if (a > b) std::swap(a, b);
            if (++edgeCount[{a, b}] > 2) return false;
        }
    }
    return true;
}

} // namespace nomad
