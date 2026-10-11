#pragma once

#include "render/math.hpp"

namespace slides_md::render
{

    // A camera orbiting a target, controlled like three.js's OrbitControls:
    // drag to rotate, wheel to zoom, pan to move the target. Input is
    // accumulated and applied gradually in update() (damping), which also
    // drives optional auto-rotation. Pure math: no GPU or browser calls.
    class OrbitCamera
    {
    public:
        static constexpr float vertical_fov = 45.0F * 3.14159265F / 180.0F;

        // Frames an axis-aligned box seen at `aspect` (width / height). With
        // `up_is_negative_y` (camera-frame data: y down, z forward) the camera
        // looks along +z from the sensor's side, otherwise along -z.
        OrbitCamera(Vec3 box_min, Vec3 box_max, float aspect, bool up_is_negative_y);

        // Drag by (dx, dy) pixels in a viewport `viewport_height` pixels tall.
        void rotate(float dx, float dy, float viewport_height);
        void pan(float dx, float dy, float viewport_height);
        // Positive `amount` zooms out, negative zooms in (wheel delta units).
        void zoom(float amount);

        // Advances damping and auto-rotation by `seconds`.
        void update(float seconds, bool auto_rotate);

        [[nodiscard]] Vec3 eye() const;

        [[nodiscard]] Vec3 target() const
        {
            return m_target;
        }

        [[nodiscard]] Mat4 view() const;
        [[nodiscard]] Mat4 projection(float aspect) const;

    private:
        // Orbit frame: `m_up` is the pole, the camera starts on `m_front`.
        Vec3 m_up;
        Vec3 m_front;
        Vec3 m_side;
        Vec3 m_target;
        float m_radius = 1;
        float m_azimuth = 0;             // around m_up, from m_front towards m_side
        float m_polar = 3.14159265F / 2; // from m_up
        float m_near = 0;
        float m_far = 1;
        // Pending input, applied a fraction at a time by update().
        float m_azimuth_delta = 0;
        float m_polar_delta = 0;
        float m_zoom_scale = 1;
        Vec3 m_pan_delta;
    };

} // namespace slides_md::render
