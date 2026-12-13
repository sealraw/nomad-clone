#!/usr/bin/env bash
# Host-side test: MeshIO roundtrip (OBJ/STL) tanpa NDK — hanya g++ + stub headers.
# Dipanggil manual atau oleh CI sebagai job ringan. Exit non-zero = fail.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
CPP="$HERE/../../app/src/main/cpp"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
g++ -std=c++17 -I"$CPP" -I"$HERE" "$HERE/sculpt_ops_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/sculpt/SculptOps.cpp" -o "$TMP/sculptops"
"$TMP/sculptops"

g++ -std=c++17 -I"$CPP" -I"$HERE" "$HERE/sculpt_engine_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/sculpt/SculptEngine.cpp" "$CPP/sculpt/Dyntopo.cpp" "$CPP/sculpt/BVH.cpp" -o "$TMP/engine"
"$TMP/engine"

g++ -std=c++17 -I"$CPP" -I"$HERE" "$HERE/dyntopo_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/sculpt/Dyntopo.cpp" -o "$TMP/dyntopo"
"$TMP/dyntopo"

g++ -std=c++17 -O2 -I"$CPP" -I"$HERE" "$HERE/bvh_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/sculpt/Dyntopo.cpp" "$CPP/sculpt/BVH.cpp" -o "$TMP/bvh"
"$TMP/bvh"

g++ -std=c++17 -I"$CPP" -I"$HERE" "$HERE/mask_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/sculpt/SculptEngine.cpp" "$CPP/sculpt/Dyntopo.cpp" "$CPP/sculpt/BVH.cpp" "$CPP/sculpt/SculptOps.cpp" "$CPP/sculpt/Mask.cpp" -o "$TMP/mask"
"$TMP/mask"
g++ -std=c++17 -O2 -I"$CPP" -I"$HERE" "$HERE/paint_test.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/mesh/MeshIO.cpp" "$CPP/sculpt/Paint.cpp" "$CPP/sculpt/Dyntopo.cpp" -o "$TMP/paint"
"$TMP/paint"
g++ -std=c++17 -O2 -I"$CPP" -I"$HERE" "$HERE/meshio_roundtrip.cpp" \
    "$CPP/mesh/Mesh.cpp" "$CPP/mesh/MeshIO.cpp" -o "$TMP/roundtrip"
"$TMP/roundtrip"
