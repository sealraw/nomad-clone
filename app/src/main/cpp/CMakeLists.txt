cmake_minimum_required(VERSION 3.22.1)
project(nomadclone CXX)

set(CMAKE_CXX_STANDARD 17)
add_library(nomad SHARED
        nomad_jni.cpp
        mesh/Mesh.cpp
        mesh/MeshIO.cpp
        sculpt/SculptOps.cpp
        sculpt/SculptEngine.cpp
        sculpt/Dyntopo.cpp
        sculpt/BVH.cpp
        sculpt/Mask.cpp
        sculpt/Paint.cpp
        render/Renderer.cpp
)

target_include_directories(nomad PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(nomad
        EGL
        GLESv3
        android
        log
)
