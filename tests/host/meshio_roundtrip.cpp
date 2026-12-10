// Roundtrip test FINAL dgn kondisi roundtrip asli (termasuk urutan write file yang sama)
#include "mesh/MeshIO.h"
#include <cstdio>
#include <cmath>
#include <string>
using namespace nomad;

static bool approxMesh(const Mesh& a, const Mesh& b) {
    if (a.faceCount() != b.faceCount()) return false;
    if (a.positions.size() != b.positions.size()) {
        // STL: vertex per-face (duplicated). Bandingkan set tri sebagai posisi.
        if (a.faceCount()*9 != (int)b.positions.size()) return false;
    }
    return true;
}

int main() {
    int fail = 0;
    Mesh src;
    src.positions = {0,0,0, 1,0,0, 0,1,0, 1,1,0};
    src.indices = {0,1,2, 1,3,2};
    src.recomputeNormals();

    std::string err;
    MeshIO::saveOBJ("/tmp/meshio-test/r.obj", src, err);
    Mesh o; MeshIO::loadOBJ("/tmp/meshio-test/r.obj", o, err);
    printf("OBJ: v=%zu f=%zu %s\n", o.vertexCount(), o.faceCount(),
        (o.vertexCount()==4 && o.faceCount()==2) ? "PASS" : "FAIL");

    MeshIO::saveSTL("/tmp/meshio-test/r.stl", src, err);
    Mesh s; MeshIO::loadSTL("/tmp/meshio-test/r.stl", s, err);
    // STL expanded: 6 vertices, geometry sama
    bool stlOK = s.faceCount()==2 && s.vertexCount()==6;
    if (stlOK) {
        // verifikasi posisi tri pertama
        float expect[9] = {0,0,0, 1,0,0, 0,1,0};
        for (int i = 0; i < 9; ++i) if (std::fabs(s.positions[i]-expect[i])>1e-4f) stlOK = false;
    }
    printf("STL: v=%zu f=%zu %s\n", s.vertexCount(), s.faceCount(), stlOK?"PASS":"FAIL");
    if (!stlOK) ++fail;
    printf("RESULT: %s\n", fail? "FAIL":"ALL PASS");
    return fail;
}
