#include "render/orbit_camera.hpp"

#include <algorithm>
#include <cmath>

namespace slides_md::render
{

    namespace
    {

        constexpr float pi = 3.14159265F;
        // Fraction of pending input applied per 60 Hz frame (as in three.js).
        constexpr float damping = 0.05F;
        // Keeps the camera off the poles, where the view's up vector degenerates.
        constexpr float min_polar = 0.01F;
        // One revolution per 30 seconds, as three.js's autoRotateSpeed = 2.
        constexpr float auto_rotate_speed = 2 * pi / 30;

    } // namespace

    OrbitCamera::OrbitCamera(Vec3 box_min, Vec3 box_max, float aspect, bool up_is_negative_y)
        : m_up{ .x = 0, .y = up_is_negative_y ? -1.0F : 1.0F, .z = 0 }
        , m_front{ .x = 0, .y = 0, .z = up_is_negative_y ? -1.0F : 1.0F }
        , m_side{ cross(m_up, m_front) }
        , m_target{ (box_min + box_max) * 0.5F }
    {
        const auto size = box_max - box_min;
        const auto bounding_radius = std::max(length(size) / 2, 1e-6F);
        // Fit the box's x/y extent into the view, from in front of its nearest
        // z face, with a small margin.
        const auto tan_half_fov = std::tan(vertical_fov / 2);
        const auto safe_aspect = aspect > 0 ? aspect : 1.0F;
        const auto fit = std::max(size.y / 2 / tan_half_fov, size.x / 2 / (tan_half_fov * safe_aspect));
        m_radius = std::max(1.1F * fit + size.z / 2, bounding_radius / 10);
        m_near = bounding_radius / 100;
        m_far = bounding_radius * 100;
    }

    void OrbitCamera::rotate(float dx, float dy, float viewport_height)
    {
        if(viewport_height <= 0)
        {
            return;
        }
        // A drag across the full viewport height turns a full circle.
        m_azimuth_delta -= 2 * pi * dx / viewport_height;
        m_polar_delta -= 2 * pi * dy / viewport_height;
    }

    void OrbitCamera::pan(float dx, float dy, float viewport_height)
    {
        if(viewport_height <= 0)
        {
            return;
        }
        // Move the target so that the point under the cursor follows it, at
        // the target's depth.
        const auto offset = eye() - m_target;
        const auto world_per_pixel = 2 * length(offset) * std::tan(vertical_fov / 2) / viewport_height;
        const auto forward = normalize(offset * -1.0F);
        const auto right = normalize(cross(forward, m_up));
        const auto screen_up = cross(right, forward);
        m_pan_delta = m_pan_delta + right * (-dx * world_per_pixel) + screen_up * (dy * world_per_pixel);
    }

    void OrbitCamera::zoom(float amount)
    {
        m_zoom_scale *= std::exp(amount * 0.001F);
    }

    void OrbitCamera::update(float seconds, bool auto_rotate)
    {
        // Frame-rate independent version of "apply 5% per frame at 60 Hz".
        const auto frames = std::clamp(seconds * 60.0F, 0.0F, 10.0F);
        const auto keep = std::pow(1 - damping, frames);
        const auto applied = 1 - keep;

        if(auto_rotate)
        {
            m_azimuth -= auto_rotate_speed * seconds;
        }
        m_azimuth += m_azimuth_delta * applied;
        m_polar = std::clamp(m_polar + m_polar_delta * applied, min_polar, pi - min_polar);
        m_target = m_target + m_pan_delta * applied;
        m_radius = std::clamp(m_radius * std::pow(m_zoom_scale, applied), m_near * 2, m_far / 2);

        m_azimuth_delta *= keep;
        m_polar_delta *= keep;
        m_pan_delta = m_pan_delta * keep;
        m_zoom_scale = std::pow(m_zoom_scale, keep);
    }

    Vec3 OrbitCamera::eye() const
    {
        const auto horizontal = std::sin(m_polar);
        const auto direction = m_front * (horizontal * std::cos(m_azimuth))
                               + m_side * (horizontal * std::sin(m_azimuth)) + m_up * std::cos(m_polar);
        return m_target + direction * m_radius;
    }

    Mat4 OrbitCamera::view() const
    {
        return look_at(eye(), m_target, m_up);
    }

    Mat4 OrbitCamera::projection(float aspect) const
    {
        return perspective(vertical_fov, aspect > 0 ? aspect : 1.0F, m_near, m_far);
    }

} // namespace slides_md::render
