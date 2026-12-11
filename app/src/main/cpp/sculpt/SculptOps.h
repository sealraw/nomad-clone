#pragma once
#include "../mesh/Mesh.h"
#include <string>
#include <cstdint>

namespace nomad {

// Sculpt command ops: dieksekusi batch (dari AI atau UI), bukan stroke.
// Tiap op = satu perintah dengan region selector + parameter tervalidasi.
// Kontrak JSON ada di docs/sculpt-command-schema.md; mirror C++ di Kotlin SculptCommandParser.
struct SculptOps {
    enum class Type : int { Smooth = 0, Inflate = 1, Scale = 2, Mirror = 3, Crease = 4, Flatten = 5 };

    // Region selector: sphere atau axis-aligned bounding box, koordinat world (mesh space).
    struct Region {
        enum class Kind : int { Sphere = 0, Box = 1 };
        Kind kind = Kind::Sphere;
        // Sphere: center + radius. Box: min + max.
        Vec3 center{0, 0, 0};
        float radius = 1.f;
        Vec3 boxMin{0, 0, 0};
        Vec3 boxMax{0, 0, 0};

        static Region sphere(const Vec3& c, float r) {
            Region reg; reg.kind = Kind::Sphere; reg.center = c; reg.radius = r; return reg;
        }
        static Region box(const Vec3& mn, const Vec3& mx) {
            Region reg; reg.kind = Kind::Box; reg.boxMin = mn; reg.boxMax = mx; return reg;
        }
        // Return true + center/radius efektif (sphere pembungkus utk box) bila intersect mesh.
        bool intersectsMesh(const Mesh& mesh) const;
        bool contains(const Vec3& p) const;
        // Falloff 1 di pusat region → 0 di tepi (smoothstep pada jarak ternormalisasi).
        float falloff(const Vec3& p) const;
        Vec3 effectiveCenter() const {
            return kind == Kind::Sphere ? center : (boxMin + boxMax) * 0.5f;
        }
        float effectiveRadius() const {
            if (kind == Kind::Sphere) return radius;
            Vec3 d = (boxMax - boxMin) * 0.5f;
            return d.length();
        }
    };

    struct Op {
        Type type = Type::Smooth;
        Region region;

        // Parameter per-op (yang tak relevan diabaikan):
        float strength = 0.5f;  // Smooth 0..1, Crease 0..1 (dipakai sbg depth normalized), Flatten 0..1
        float amount   = 0.1f;  // Inflate: offset radius dunia, 0..1
        float factor   = 1.f;   // Scale: 0.1..10
        int   axis     = 0;     // Mirror: 0=X 1=Y 2=Z
        float depth    = 0.5f;  // Crease: 0..1
    };

    // Validasi + eksekusi. err diisi pesan asli saat gagal (region tak intersect, param di luar range).
    // Mesh positions berubah langsung; normals direcompute. Undo = tanggung jawab caller (snapshot).
    static bool apply(Mesh& mesh, const Op& op, std::string& err);

    // Validasi param tanpa eksekusi (dipakai parser sebelum menampilkan ringkasan).
    static bool validate(const Op& op, std::string& err);

private:
    static void collectVertices(const Mesh& mesh, const Region& reg, std::vector<uint32_t>& out);
    static bool applySmooth(Mesh& mesh, const Op& op, std::string& err);
    static bool applyInflate(Mesh& mesh, const Op& op, std::string& err);
    static bool applyScale(Mesh& mesh, const Op& op, std::string& err);
    static bool applyMirror(Mesh& mesh, const Op& op, std::string& err);
    static bool applyCrease(Mesh& mesh, const Op& op, std::string& err);
    static bool applyFlatten(Mesh& mesh, const Op& op, std::string& err);
};

} // namespace nomad
