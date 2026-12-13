#include "MeshIO.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <cmath>

namespace nomad {

static bool readAll(const std::string& path, std::string& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open: " + path; return false; }
    std::ostringstream ss; ss << f.rdbuf();
    out = ss.str();
    return true;
}

// ---------- OBJ ----------
bool MeshIO::loadOBJData(const std::string& data, Mesh& out, std::string& err) {
    std::vector<Vec3> raw, rawCol;
    std::istringstream in(data);
    std::string line;
    while (std::getline(in, line)) {
        if (line.compare(0, 2, "v ") == 0) {
            float x, y, z, r = 1.f, g = 1.f, b = 1.f;
            int n = sscanf(line.c_str(), "v %f %f %f %f %f %f", &x, &y, &z, &r, &g, &b);
            if (n >= 3) {
                raw.push_back({x, y, z});
                // Vertex color opsional (format 'v x y z r g b', 0..1). Baris 3-angka = putih.
                rawCol.push_back({n >= 6 ? r : 1.f, n >= 6 ? g : 1.f, n >= 6 ? b : 1.f});
            }
        } else if (line.compare(0, 2, "f ") == 0) {
            // f v1[/..] v2[/..] v3[/..] [v4...] → fan-triangulate
            int vi[16]; int n = 0;
            const char* p = line.c_str() + 2;
            while (n < 16 && *p) {
                while (*p == ' ') ++p;
                if (!*p) break;
                int idx = atoi(p);
                if (idx == 0) break;
                vi[n++] = idx;
                while (*p && *p != ' ') ++p;
            }
            if (n >= 3) {
                for (int i = 1; i + 1 < n; ++i) {
                    out.indices.push_back(vi[0] - 1);
                    out.indices.push_back(vi[i] - 1);
                    out.indices.push_back(vi[i + 1] - 1);
                }
            }
        }
    }
    if (out.indices.empty() || raw.empty()) { err = "OBJ has no geometry"; return false; }
    // Reindex vertex unik (OBJ f bisa index ulang vertex)
    out.positions.resize(raw.size() * 3);
    // Vertex color: penuh bila ada warna non-putih; kosong = default putih di renderer.
    bool anyColored = false;
    for (const Vec3& c : rawCol) if (c.x != 1.f || c.y != 1.f || c.z != 1.f) { anyColored = true; break; }
    if (anyColored) {
        out.colors.resize(raw.size() * 3, 1.f);
        for (size_t i = 0; i < raw.size(); ++i) {
            out.colors[i * 3] = rawCol[i].x;
            out.colors[i * 3 + 1] = rawCol[i].y;
            out.colors[i * 3 + 2] = rawCol[i].z;
        }
    }
    for (uint32_t& idx : out.indices)
        if (idx >= raw.size()) { err = "OBJ index out of range"; return false; }
    out.recomputeNormals();
    return true;
}

bool MeshIO::loadOBJ(const std::string& path, Mesh& out, std::string& err) {
    std::string data;
    if (!readAll(path, data, err)) return false;
    return loadOBJData(data, out, err);
}

bool MeshIO::saveOBJ(const std::string& path, const Mesh& in, std::string& err) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "cannot write: " + path; return false; }
    bool hasCol = in.colors.size() >= in.vertexCount() * 3;
    for (size_t i = 0; i < in.vertexCount(); ++i) {
        f << "v " << in.positions[i*3] << " " << in.positions[i*3+1] << " " << in.positions[i*3+2];
        if (hasCol)
            f << " " << in.colors[i*3] << " " << in.colors[i*3+1] << " " << in.colors[i*3+2];
        f << "\n";
    }
    for (size_t i = 0; i + 2 < in.indices.size(); i += 3)
        f << "f " << (in.indices[i]+1) << " " << (in.indices[i+1]+1) << " " << (in.indices[i+2]+1) << "\n";
    return f.good();
}

// ---------- STL binary ----------
static uint16_t rd16(const uint8_t* p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t rd32(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }

bool MeshIO::loadSTL(const std::string& path, Mesh& out, std::string& err) {
    std::string data;
    if (!readAll(path, data, err)) return false;
    const uint8_t* p = (const uint8_t*)data.data();
    size_t size = data.size();
    // Deteksi: binary STL kalau header 80 byte + 4 byte count + count*50 == size
    bool binary = false;
    uint32_t triCount = 0;
    if (size >= 84) {
        triCount = rd32(p + 80);
        if (84u + (uint64_t)triCount * 50u == size) binary = true;
    }
    out.clear();
    if (binary) {
        out.positions.reserve((size_t)triCount * 9);
        out.indices.reserve((size_t)triCount * 3);
        for (uint32_t t = 0; t < triCount; ++t) {
            const uint8_t* rec = p + 84 + (size_t)t * 50;
            float v[9];
            memcpy(v, rec + 12, 36);
            for (int k = 0; k < 3; ++k) {
                uint32_t base = (uint32_t)(t * 3 + k);
                for (int c = 0; c < 3; ++c) out.positions.push_back(v[k*3+c]);
                out.indices.push_back(base);
            }
        }
    } else {
        // ASCII STL
        std::istringstream in(data);
        std::string tok;
        while (in >> tok) {
            if (tok != "vertex") continue;
            float x, y, z;
            if (in >> x >> y >> z) {
                uint32_t base = (uint32_t)out.vertexCount();
                out.positions.push_back(x); out.positions.push_back(y); out.positions.push_back(z);
                out.indices.push_back(base);
            }
        }
    }
    if (out.faceCount() == 0) { err = "STL has no triangles"; return false; }
    out.recomputeNormals();
    return true;
}

bool MeshIO::saveSTL(const std::string& path, const Mesh& in, std::string& err) {
    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "cannot write: " + path; return false; }
    char header[80]; memset(header, 0, 80); strcpy(header, "nomad-clone");
    f.write(header, 80);
    uint32_t nTri = (uint32_t)in.faceCount();
    f.write((const char*)&nTri, 4);
    for (size_t i = 0; i + 2 < in.indices.size(); i += 3) {
        Vec3 p0(in.positions[in.indices[i]*3],   in.positions[in.indices[i]*3+1],   in.positions[in.indices[i]*3+2]);
        Vec3 p1(in.positions[in.indices[i+1]*3], in.positions[in.indices[i+1]*3+1], in.positions[in.indices[i+1]*3+2]);
        Vec3 p2(in.positions[in.indices[i+2]*3], in.positions[in.indices[i+2]*3+1], in.positions[in.indices[i+2]*3+2]);
        Vec3 n = (p1 - p0).cross(p2 - p0).normalized();
        float rec[12] = {n.x, n.y, n.z, p0.x, p0.y, p0.z, p1.x, p1.y, p1.z, p2.x, p2.y, p2.z};
        f.write((const char*)rec, 48);
        uint16_t attr = 0; f.write((const char*)&attr, 2);
    }
    return f.good();
}

// ---------- PLY ascii (triangles only) ----------
bool MeshIO::loadPLY(const std::string& path, Mesh& out, std::string& err) {
    std::string data;
    if (!readAll(path, data, err)) return false;
    std::istringstream in(data);
    std::string line;
    int vCount = 0, fCount = 0;
    bool headerDone = false, isAscii = false;
    while (std::getline(in, line)) {
        if (line.compare(0, 6, "format") == 0 && line.find("ascii") != std::string::npos) isAscii = true;
        if (sscanf(line.c_str(), "element vertex %d", &vCount) == 1) continue;
        if (sscanf(line.c_str(), "element face %d", &fCount) == 1) continue;
        if (line.compare(0, 10, "end_header") == 0) { headerDone = true; break; }
    }
    if (!headerDone || !isAscii) { err = "PLY: only ASCII triangle PLY supported"; return false; }
    out.clear();
    for (int i = 0; i < vCount; ++i) {
        float x, y, z;
        in >> x >> y >> z;
        in.ignore(1 << 16, '\n'); // buang sisa properti (nx ny nz / colors)
        out.positions.push_back(x); out.positions.push_back(y); out.positions.push_back(z);
    }
    for (int i = 0; i < fCount; ++i) {
        int n, a, b, c;
        in >> n >> a >> b >> c;
        if (n == 3 && a < vCount && b < vCount && c < vCount) {
            out.indices.push_back(a); out.indices.push_back(b); out.indices.push_back(c);
        }
    }
    if (out.faceCount() == 0) { err = "PLY has no triangles"; return false; }
    out.recomputeNormals();
    return true;
}

} // namespace nomad
