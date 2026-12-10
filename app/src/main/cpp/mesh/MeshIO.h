#pragma once
#include "Mesh.h"
#include <string>
#include <vector>

namespace nomad {

// Loader/writer: OBJ (v/vn/f), STL binary, PLY ascii, GLB minimal (positions only MVP).
// Return false + error string jika gagal parse — TIDAK ada fallback silent.
struct MeshIO {
    static bool loadOBJ(const std::string& path, Mesh& out, std::string& err);
    static bool loadOBJData(const std::string& data, Mesh& out, std::string& err);
    static bool loadSTL(const std::string& path, Mesh& out, std::string& err);
    static bool loadPLY(const std::string& path, Mesh& out, std::string& err);
    static bool saveOBJ(const std::string& path, const Mesh& in, std::string& err);
    static bool saveSTL(const std::string& path, const Mesh& in, std::string& err);
};

} // namespace nomad
