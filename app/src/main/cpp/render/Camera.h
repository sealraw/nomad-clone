#pragma once
#include <algorithm>
#include <cmath>

namespace nomad {

// Orbit camera MVP: target di origin, theta/phi spherical + distance.
class Camera {
public:
    void setViewport(int w, int h) { m_w = w; m_h = h; }
    void orbitDelta(float dx, float dy) {
        m_theta += dx * 0.01f;
        m_phi = std::clamp(m_phi + dy * 0.01f, 0.05f, 3.05f);
        m_dirty = true;
    }
    void zoomDelta(float d) {
        m_dist = std::clamp(m_dist * (1.f + d), 0.5f, 20.f);
        m_dirty = true;
    }
    void panDelta(float dx, float dy) {
        // MVP: pan di plane kamera; fase lanjut pakai right/up vector penuh
        m_target.x += dx * 0.002f * m_dist;
        m_target.y -= dy * 0.002f * m_dist;
        m_dirty = true;
    }

    Mat4 view() const {
        update();
        return m_view;
    }
    Mat4 proj() const {
        update();
        return m_proj;
    }

    // Ray dari screen space ke world space (for picking).
    void screenRay(float sx, float sy, Vec3& origin, Vec3& dir) const {
        update();
        float ndcX = (sx / m_w) * 2.f - 1.f;
        float ndcY = 1.f - (sy / m_h) * 2.f;
        // MVP: reconstruct dari spherical langsung (akurat utk orbit-only)
        float aspect = (float)m_w / (float)m_h;
        float tanF = std::tan(fovY * 0.5f);
        Vec3 fwd = (m_target - eyePos()).normalized();
        Vec3 right = fwd.cross(Vec3(0,1,0)).normalized();
        Vec3 up = right.cross(fwd);
        dir = (fwd + right * (ndcX * tanF * aspect) + up * (ndcY * tanF)).normalized();
        origin = eyePos();
    }

    Vec3 eyePos() const {
        update();
        return m_eye;
    }

    static constexpr float fovY = 1.05f; // ~60 deg

private:
    void update() const {
        if (!m_dirty) return;
        float ct = std::cos(m_theta), st = std::sin(m_theta);
        float cp = std::cos(m_phi), sp = std::sin(m_phi);
        m_eye = Vec3(m_target.x + m_dist * sp * ct,
                     m_target.y + m_dist * cp,
                     m_target.z + m_dist * sp * st);
        m_view = Mat4::lookAt(m_eye, m_target, Vec3(0,1,0));
        float aspect = m_h > 0 ? (float)m_w / m_h : 1.f;
        m_proj = Mat4::perspective(fovY, aspect, 0.05f, 100.f);
        m_dirty = false;
    }
    float m_theta = 0.8f, m_phi = 1.1f, m_dist = 4.f;
    Vec3 m_target{0, 0, 0};
    int m_w = 1, m_h = 1;
    mutable Mat4 m_view, m_proj;
    mutable Vec3 m_eye;
    mutable bool m_dirty = true;
};

} // namespace nomad
