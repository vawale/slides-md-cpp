#pragma once

#include "render/orbit_camera.hpp"

#include <emscripten/html5.h>
#include <emscripten/html5_webgl.h>

#include <GLES3/gl3.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>

namespace slides_md::render::webgl2
{

    struct ViewOptions
    {
        float point_size = 2;
        bool up_is_negative_y = false;
        bool auto_rotate = false;
        std::string background; // CSS hex color (#rgb or #rrggbb); empty means transparent
    };

    // Draws a packed point cloud (see core/point_cloud.hpp) into a <canvas>
    // with WebGL2, and orbits it with the mouse or touch. Owns its WebGL context and
    // its requestAnimationFrame loop; both stop when the view is destroyed.
    class PointCloudView
    {
    public:
        // `canvas_selector` is a CSS selector for a canvas already in the
        // document. On failure, error() is non-empty and nothing is drawn.
        PointCloudView(std::string canvas_selector, std::span<const std::byte> packed, ViewOptions options);
        ~PointCloudView();

        PointCloudView(const PointCloudView &) = delete;
        PointCloudView &operator=(const PointCloudView &) = delete;
        PointCloudView(PointCloudView &&) = delete;
        PointCloudView &operator=(PointCloudView &&) = delete;

        [[nodiscard]] const std::string &error() const
        {
            return m_error;
        }

    private:
        bool init_gl(std::span<const std::byte> packed);
        void register_input();
        void schedule_frame();
        void draw_frame(double time_ms);
        void resize_canvas();

        static bool on_frame(double time_ms, void *self);
        static bool on_mouse(int event_type, const EmscriptenMouseEvent *event, void *self);
        static bool on_touch(int event_type, const EmscriptenTouchEvent *event, void *self);
        static bool on_wheel(int event_type, const EmscriptenWheelEvent *event, void *self);

        std::string m_selector;
        ViewOptions m_options;
        std::string m_error;
        std::optional<std::array<float, 4>> m_background;

        EMSCRIPTEN_WEBGL_CONTEXT_HANDLE m_context = 0;
        GLuint m_program = 0;
        GLuint m_vertex_array = 0;
        GLuint m_position_buffer = 0;
        GLuint m_color_buffer = 0;
        GLint m_mvp_location = -1;
        GLint m_point_size_location = -1;
        GLsizei m_count = 0;
        Mat4 m_model = identity();

        std::optional<OrbitCamera> m_camera;
        int m_width = 0; // canvas size in device pixels
        int m_height = 0;
        double m_css_height = 0;
        int m_frame_request = 0;
        double m_last_frame_ms = 0;
        enum class Drag
        {
            none,
            rotate,
            pan,
        } m_drag = Drag::none;

        // The fingers on the canvas as of the last touch event: their number,
        // midpoint and (for two or more) the distance between the first two.
        struct Touch
        {
            std::size_t fingers = 0;
            float x = 0;
            float y = 0;
            float spread = 0;
        } m_touch;
    };

} // namespace slides_md::render::webgl2
