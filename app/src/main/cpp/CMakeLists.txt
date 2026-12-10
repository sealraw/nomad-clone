cmake_minimum_required(VERSION 3.22.1)
project(nomadclone CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(nomad SHARED
        nomad_jni.cpp
        mesh/Mesh.cpp
        mesh/MeshIO.cpp
        sculpt/SculptEngine.cpp
        render/Renderer.cpp
        render/Camera.cpp
)

target_include_directories(nomad PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(nomad
        EGL
        GLESv3
        android
        log
)
