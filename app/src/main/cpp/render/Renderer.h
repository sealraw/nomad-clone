#pragma once
#include "../sculpt/SculptEngine.h"
#include "Camera.h"

namespace nomad {

// GLES3 renderer: matcap-style shading MVP (half-lambert + rim), grid floor, wireframe overlay opsional.
// NOT IMPLEMENTED (ditandai jelas): PBR penuh, matcap texture import, SSAO, shadows.
class Renderer {
public:
    bool init();
    void resize(int w, int h);
    void render(const SculptEngine& engine, const Camera& camera);
    ~Renderer();

private:
    void uploadMesh(const SculptEngine& engine);
    void drawGrid(const Camera& camera);
    unsigned m_program = 0, m_gridProgram = 0;
    unsigned m_vao = 0, m_vboPos = 0, m_vboNrm = 0, m_ibo = 0;
    int m_gridLines = 0;
    unsigned m_gridVao = 0, m_gridVbo = 0;
    int m_w = 1, m_h = 1;
    size_t m_indexCount = 0;
    uint32_t m_lastIndexCount = 0;
    bool m_meshUploaded = false;
};

} // namespace nomad
