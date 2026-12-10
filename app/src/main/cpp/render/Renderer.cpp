#include "Renderer.h"
#include <GLES3/gl3.h>
#include <android/log.h>
#include <cmath>
#include <vector>

#define LOG_TAG "nomad-render"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace nomad {

static const char* kMeshVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
uniform mat4 uView, uProj;
out vec3 vNormal;
out vec3 vWorld;
void main() {
    vNormal = aNormal;
    gl_Position = uProj * uView * vec4(aPos, 1.0);
})";

static const char* kMeshFS = R"(#version 300 es
precision highp float;
in vec3 vNormal;
uniform vec3 uBaseColor;
out vec4 fragColor;
void main() {
    vec3 n = normalize(vNormal);
    // Matcap-lite: half-lambert dua lampu + rim, tanpa texture (NOT IMPLEMENTED: matcap image, PBR)
    float l1 = dot(n, normalize(vec3(0.5, 0.8, 0.6))) * 0.5 + 0.5;
    float l2 = dot(n, normalize(vec3(-0.6, 0.3, -0.5))) * 0.5 + 0.5;
    float rim = pow(1.0 - abs(n.z), 2.0) * 0.25;
    vec3 c = uBaseColor * (0.35 + 0.55 * l1 + 0.25 * l2) + vec3(rim);
    fragColor = vec4(c, 1.0);
})";

static const char* kGridVS = R"(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
uniform mat4 uView, uProj;
void main() { gl_Position = uProj * uView * vec4(aPos, 1.0); })";

static const char* kGridFS = R"(#version 300 es
precision highp float;
uniform vec4 uColor;
out vec4 fragColor;
void main() { fragColor = uColor; })";

static unsigned compile(const char* vs, const char* fs, const char* tag) {
    unsigned p = glCreateProgram();
    unsigned v = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(v, 1, &vs, nullptr); glCompileShader(v);
    int ok; glGetShaderiv(v, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(v, 512, nullptr, log); LOGE("%s VS: %s", tag, log); }
    unsigned f = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(f, 1, &fs, nullptr); glCompileShader(f);
    glGetShaderiv(f, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[512]; glGetShaderInfoLog(f, 512, nullptr, log); LOGE("%s FS: %s", tag, log); }
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[512]; glGetProgramInfoLog(p, 512, nullptr, log); LOGE("%s LINK: %s", tag, log); }
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

bool Renderer::init() {
    m_program = compile(kMeshVS, kMeshFS, "mesh");
    m_gridProgram = compile(kGridVS, kGridFS, "grid");

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vboPos);
    glGenBuffers(1, &m_vboNrm);
    glGenBuffers(1, &m_ibo);

    // Grid 20x20
    std::vector<float> grid;
    const float s = 10.f, step = 0.5f;
    for (float i = -s; i <= s + 0.001f; i += step) {
        grid.insert(grid.end(), {i, 0, -s, i, 0, s});
        grid.insert(grid.end(), {-s, 0, i, s, 0, i});
    }
    glGenVertexArrays(1, &m_gridVao);
    glGenBuffers(1, &m_gridVbo);
    glBindVertexArray(m_gridVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_gridVbo);
    glBufferData(GL_ARRAY_BUFFER, grid.size() * sizeof(float), grid.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    m_gridLines = (int)(grid.size() / 6);

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.12f, 0.13f, 0.15f, 1.f);
    return true;
}

void Renderer::resize(int w, int h) {
    m_w = w; m_h = h;
    glViewport(0, 0, w, h);
}

void Renderer::uploadMesh(const SculptEngine& engine) {
    const Mesh& mesh = engine.mesh;
    if (mesh.positions.empty()) return;
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ARRAY_BUFFER, m_vboPos);
    glBufferData(GL_ARRAY_BUFFER, mesh.positions.size() * sizeof(float), mesh.positions.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, m_vboNrm);
    glBufferData(GL_ARRAY_BUFFER, mesh.normals.size() * sizeof(float), mesh.normals.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(uint32_t), mesh.indices.data(), GL_DYNAMIC_DRAW);
    m_indexCount = mesh.indices.size();
}

void Renderer::render(const SculptEngine& engine, const Camera& camera) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const Mat4& view = camera.view();
    const Mat4& proj = camera.proj();

    // Grid
    glUseProgram(m_gridProgram);
    glUniformMatrix4fv(glGetUniformLocation(m_gridProgram, "uView"), 1, GL_FALSE, view.m);
    glUniformMatrix4fv(glGetUniformLocation(m_gridProgram, "uProj"), 1, GL_FALSE, proj.m);
    glUniform4f(glGetUniformLocation(m_gridProgram, "uColor"), 0.25f, 0.27f, 0.30f, 1.f);
    glBindVertexArray(m_gridVao);
    glDrawArrays(GL_LINES, 0, m_gridLines);

    // Mesh — re-upload tiap frame hanya jika topologi/vertex berubah (sculpt = tiap frame stroke)
    uploadMesh(engine);
    glUseProgram(m_program);
    glUniformMatrix4fv(glGetUniformLocation(m_program, "uView"), 1, GL_FALSE, view.m);
    glUniformMatrix4fv(glGetUniformLocation(m_program, "uProj"), 1, GL_FALSE, proj.m);
    glUniform3f(glGetUniformLocation(m_program, "uBaseColor"), 0.72f, 0.70f, 0.66f);
    glBindVertexArray(m_vao);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ibo);
    glDrawElements(GL_TRIANGLES, (GLsizei)m_indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

Renderer::~Renderer() {
    if (m_program) glDeleteProgram(m_program);
    if (m_gridProgram) glDeleteProgram(m_gridProgram);
}

} // namespace nomad
