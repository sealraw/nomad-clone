// Host test vertex paint: color attribute per vertex, brush paint (falloff smoothstep),
// dyntopo color carry, OBJ export dgn ekstensi standar 'v x y z r g b' (0..1 float,
// backward-compatible dgn loader lama 3-angka = putih).
#include "mesh/Mesh.h"
#include "math/Mat4.h"
#include "mesh/MeshIO.h"
#include "sculpt/Dyntopo.h"
#include "sculpt/Paint.h"
#include "SphereMesh.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <sstream>
#include <vector>

using namespace nomad;

static int g_fail = 0;
#define CHECK(cond, name) do { \
    if (cond) printf("%-30s PASS\n", name); \
    else { printf("%-30s FAIL\n", name); ++g_fail; } \
} while (0)

static Vec3 pos(const Mesh& m, uint32_t vi) {
    return Vec3(m.positions[vi*3], m.positions[vi*3+1], m.positions[vi*3+2]);
}

int main() {
    // --- paint: pole merah penuh, jarak-jauh tetap putih, falloff monotonic ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Paint::brushPaint(m, Vec3(0,0,1), 0.5f, 1.f, 0.f, 0.f); // merah penuh
        // Pole: vertex terdekat (0,0,1) → w=1 → merah penuh.
        uint32_t pole = 0; float best = 1e9f;
        for (uint32_t vi = 0; vi < m.vertexCount(); ++vi) {
            Vec3 p(m.positions[vi*3], m.positions[vi*3+1], m.positions[vi*3+2]);
            float d = (p - Vec3(0,0,1)).length();
            if (d < best) { best = d; pole = vi; }
        }
        CHECK(m.colors[pole*3] > 0.99f && m.colors[pole*3+1] < 0.01f && m.colors[pole*3+2] < 0.01f,
              "paint-full-at-pole");
        // Di luar radius+margin: tetap putih.
        int white = 0;
        for (uint32_t vi = 0; vi < m.vertexCount(); ++vi) {
            Vec3 p(m.positions[vi*3], m.positions[vi*3+1], m.positions[vi*3+2]);
            if ((p - Vec3(0,0,1)).length() > 0.6f &&
                m.colors[vi*3] > 0.99f && m.colors[vi*3+1] > 0.99f && m.colors[vi*3+2] > 0.99f) ++white;
        }
        CHECK(white > 100, "paint-leaves-rest-white");
        // Falloff monotonic: green (kembali ke 1) menurun mendekati pole.
        int monoOk = 0, monoPairs = 0;
        for (uint32_t vi = 0; vi < m.vertexCount(); ++vi) {
            Vec3 p(m.positions[vi*3], m.positions[vi*3+1], m.positions[vi*3+2]);
            float d = (p - Vec3(0,0,1)).length();
            if (d < 0.45f) {
                for (uint32_t vj = 0; vj < m.vertexCount(); ++vj) {
                    Vec3 q(m.positions[vj*3], m.positions[vj*3+1], m.positions[vj*3+2]);
                    if ((q - Vec3(0,0,1)).length() < d - 0.05f) {
                        if (m.colors[vj*3+1] <= m.colors[vi*3+1] + 1e-4f) ++monoOk;
                        break;
                    }
                }
            }
        }
        printf("  paint: pole=(%.2f,%.2f,%.2f) mono=%d\n",
               m.colors[pole*3], m.colors[pole*3+1], m.colors[pole*3+2], monoOk);
        CHECK(monoOk > 5, "paint-falloff-monotonic");
    }

    // --- paint parsial di jarak tengah: blend proporsional smoothstep ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Paint::brushPaint(m, Vec3(0,0,1), 0.4f, 0.f, 0.f, 1.f); // biru penuh
        // Vertex pada jarak ~0.2 dari pole (r=0.4): w=smoothstep(1-0.5)=0.5.
        // Blend putih→biru: kanal MERAH turun ke ~0.5; kanal biru tetap 1.
        float midR = -1.f;
        for (uint32_t vi = 0; vi < m.vertexCount(); ++vi) {
            Vec3 p(m.positions[vi*3], m.positions[vi*3+1], m.positions[vi*3+2]);
            float d = (p - Vec3(0,0,1)).length();
            if (d > 0.18f && d < 0.21f) {
                midR = m.colors[vi*3];
                break;
            }
        }
        printf("  mid-ring red=%.3f (expect ~0.5)\n", midR);
        CHECK(midR > 0.35f && midR < 0.65f, "paint-smoothstep-midring");
    }

    // --- OBJ export dgn 'v x y z r g b' + re-import roundtrip persis ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Paint::brushPaint(m, Vec3(0,0,1), 0.8f, 1.f, 0.5f, 0.f);
        std::string path = "/tmp/test_paint.obj";
        std::string err;
        bool ok = MeshIO::saveOBJ(path, m, err);
        CHECK(ok, "paint-obj-export-ok");

        // Baris v harus punya 6 angka: x y z r g b
        std::ifstream in(path);
        std::string line;
        int sixNums = 0, vLines = 0;
        while (std::getline(in, line)) {
            if (line.rfind("v ", 0) == 0) {
                ++vLines;
                std::istringstream ss(line.substr(2));
                float a[6];
                int cnt = 0;
                while (ss >> a[cnt] && cnt < 6) ++cnt;
                if (cnt == 6) ++sixNums;
            }
        }
        printf("  OBJ: %d v-lines, %d dgn 6 angka\n", vLines, sixNums);
        CHECK(vLines == (int)m.vertexCount(), "paint-obj-v-count");
        CHECK(sixNums == vLines, "paint-obj-six-numbers");

        // Re-import: warna masuk kembali untuk SEMUA vertex (roundtrip persis).
        Mesh m2;
        bool ok2 = MeshIO::loadOBJ(path, m2, err);
        CHECK(ok2 && m2.vertexCount() == m.vertexCount(), "paint-obj-reimport");
        int match = 0, painted = 0;
        for (uint32_t vi = 0; vi < m.vertexCount(); ++vi) {
            float dr = std::fabs(m.colors[vi*3] - m2.colors[vi*3]);
            float dg = std::fabs(m.colors[vi*3+1] - m2.colors[vi*3+1]);
            float db = std::fabs(m.colors[vi*3+2] - m2.colors[vi*3+2]);
            if (dr < 1e-4f && dg < 1e-4f && db < 1e-4f) ++match;
            if (m2.colors[vi*3] > 0.5f) ++painted;
        }
        printf("  reimport color-match: %d/%zu\n", match, m.vertexCount());
        CHECK(match == (int)m.vertexCount(), "paint-obj-roundtrip-color");

        // Loader OBJ tanpa warna (3-angka) tetap didukung → default putih.
        Mesh m3;
        bool ok3 = MeshIO::loadOBJData("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n", m3, err);
        CHECK(ok3 && m3.colors.empty(), "paint-obj-3num-default");
    }

    // --- dyntopo color carry: mid vertex = rata-rata endpoints ---
    {
        Mesh m = SphereMesh(48, 32).mesh;
        Paint::fill(m, 0.f, 0.f, 1.f); // biru penuh
        size_t vBefore = m.vertexCount();
        nomad::Dyntopo::subdivideInRadius(m, Vec3(0,0,1), 0.5f, 0.05f, 3);
        CHECK(m.vertexCount() > vBefore, "dyntopo-subdivides");
        bool allBlue = true;
        for (size_t i = 2; i < m.colors.size(); i += 3)
            if (m.colors[i] < 0.99f) { allBlue = false; break; }
        CHECK(m.colors.size() == m.vertexCount() * 3 && allBlue, "dyntopo-color-carry");
        CHECK(nomad::Dyntopo::isEdgeManifold(m), "dyntopo-color-manifold");
    }
    printf("RESULT: %s\n", g_fail ? "FAIL" : "ALL PASS");
    return g_fail ? 1 : 0;
}
