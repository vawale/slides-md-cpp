#include "render/webgl2/point_cloud_view.hpp"

#include "core/point_cloud.hpp"

#include <emscripten/console.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <span>
#include <string_view>

namespace slides_md::render::webgl2
{

    namespace
    {

        // Positions arrive as normalized uint16 (the GPU sees [0, 1]); the
        // model matrix maps them back to the cloud's bounding box.
        constexpr std::string_view vertex_shader_source = R"(#version 300 es
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_color;
uniform mat4 u_mvp;
uniform float u_point_size;
out vec3 v_color;
void main() {
    gl_Position = u_mvp * vec4(a_position, 1.0);
    gl_PointSize = u_point_size;
    v_color = a_color;
}
)";

        // PLY colors are sRGB bytes and nothing is lit, so they go to the
        // screen unchanged.
        constexpr std::string_view fragment_shader_source = R"(#version 300 es
precision mediump float;
in vec3 v_color;
out vec4 out_color;
void main() {
    out_color = vec4(v_color, 1.0);
}
)";

        constexpr GLuint position_attribute = 0;
        constexpr GLuint color_attribute = 1;
        // Shown for clouds without colors (matches the three.js renderer).
        constexpr std::array uncolored = { 0x42 / 255.0F, 0xaf / 255.0F, 0xfa / 255.0F };

        std::string shader_log(GLuint shader)
        {
            GLint length = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
            std::string log(static_cast<std::size_t>(std::max(length, 1)), '\0');
            glGetShaderInfoLog(shader, length, nullptr, log.data());
            return log;
        }

        GLuint compile_shader(GLenum type, std::string_view source, std::string &error)
        {
            const auto shader = glCreateShader(type);
            const auto *text = source.data();
            const auto size = static_cast<GLint>(source.size());
            glShaderSource(shader, 1, &text, &size);
            glCompileShader(shader);
            GLint ok = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if(ok == GL_FALSE)
            {
                error = "shader compilation failed: " + shader_log(shader);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        GLuint link_program(std::string &error)
        {
            const auto vertex = compile_shader(GL_VERTEX_SHADER, vertex_shader_source, error);
            const auto fragment = compile_shader(GL_FRAGMENT_SHADER, fragment_shader_source, error);
            if(vertex == 0 || fragment == 0)
            {
                glDeleteShader(vertex);
                glDeleteShader(fragment);
                return 0;
            }
            const auto program = glCreateProgram();
            glAttachShader(program, vertex);
            glAttachShader(program, fragment);
            glLinkProgram(program);
            // The program keeps what it needs; the shader objects can go.
            glDeleteShader(vertex);
            glDeleteShader(fragment);
            GLint ok = GL_FALSE;
            glGetProgramiv(program, GL_LINK_STATUS, &ok);
            if(ok == GL_FALSE)
            {
                error = "shader program failed to link";
                glDeleteProgram(program);
                return 0;
            }
            return program;
        }

        std::optional<unsigned> hex_digit(char c)
        {
            if(c >= '0' && c <= '9')
            {
                return static_cast<unsigned>(c - '0');
            }
            if(c >= 'a' && c <= 'f')
            {
                return static_cast<unsigned>(c - 'a' + 10);
            }
            if(c >= 'A' && c <= 'F')
            {
                return static_cast<unsigned>(c - 'A' + 10);
            }
            return std::nullopt;
        }

        // Parses "#rgb" or "#rrggbb" into RGBA in [0, 1].
        std::optional<std::array<float, 4>> parse_hex_color(std::string_view text)
        {
            if(!text.starts_with('#') || (text.size() != 4 && text.size() != 7))
            {
                return std::nullopt;
            }
            const auto digits = text.substr(1);
            const std::size_t width = digits.size() / 3; // 1 or 2 digits per channel
            std::array<float, 4> rgba{ 0, 0, 0, 1 };
            for(std::size_t channel = 0; channel < 3; ++channel)
            {
                const auto high = hex_digit(digits.at(channel * width));
                const auto low = hex_digit(digits.at(channel * width + width - 1));
                if(!high || !low)
                {
                    return std::nullopt;
                }
                rgba.at(channel) = static_cast<float>(*high * 16 + *low) / 255.0F;
            }
            return rgba;
        }

    } // namespace

    PointCloudView::PointCloudView(std::string canvas_selector, std::span<const std::byte> packed, ViewOptions options)
        : m_selector(std::move(canvas_selector))
        , m_options(std::move(options))
    {
        if(!m_options.background.empty())
        {
            m_background = parse_hex_color(m_options.background);
            if(!m_background)
            {
                const auto message =
                    "pointcloud: ignoring background '" + m_options.background + "' (use #rgb or #rrggbb)";
                emscripten_console_warn(message.c_str());
            }
        }
        if(!init_gl(packed))
        {
            return;
        }
        register_input();
        schedule_frame();
    }

    PointCloudView::~PointCloudView()
    {
        if(m_frame_request != 0)
        {
            emscripten_cancel_animation_frame(m_frame_request);
        }
        const auto *target = m_selector.c_str();
        emscripten_set_mousedown_callback(target, nullptr, false, nullptr);
        emscripten_set_mousemove_callback(target, nullptr, false, nullptr);
        emscripten_set_mouseup_callback(target, nullptr, false, nullptr);
        emscripten_set_mouseleave_callback(target, nullptr, false, nullptr);
        emscripten_set_wheel_callback(target, nullptr, false, nullptr);
        emscripten_set_touchstart_callback(target, nullptr, false, nullptr);
        emscripten_set_touchmove_callback(target, nullptr, false, nullptr);
        emscripten_set_touchend_callback(target, nullptr, false, nullptr);
        emscripten_set_touchcancel_callback(target, nullptr, false, nullptr);
        if(m_context != 0)
        {
            emscripten_webgl_make_context_current(m_context);
            glDeleteBuffers(1, &m_position_buffer);
            glDeleteBuffers(1, &m_color_buffer);
            glDeleteVertexArrays(1, &m_vertex_array);
            glDeleteProgram(m_program);
            emscripten_webgl_destroy_context(m_context);
        }
    }

    bool PointCloudView::init_gl(std::span<const std::byte> packed)
    {
        const auto cloud = unpack(packed);
        if(!cloud)
        {
            m_error = cloud.error();
            return false;
        }

        EmscriptenWebGLContextAttributes attributes;
        emscripten_webgl_init_context_attributes(&attributes);
        attributes.majorVersion = 2;
        attributes.minorVersion = 0;
        attributes.antialias = true;
        attributes.alpha = !m_background.has_value();
        attributes.premultipliedAlpha = true;
        m_context = emscripten_webgl_create_context(m_selector.c_str(), &attributes);
        if(m_context <= 0)
        {
            m_context = 0;
            m_error = "WebGL2 is not available";
            return false;
        }
        emscripten_webgl_make_context_current(m_context);

        m_program = link_program(m_error);
        if(m_program == 0)
        {
            return false;
        }
        m_mvp_location = glGetUniformLocation(m_program, "u_mvp");
        m_point_size_location = glGetUniformLocation(m_program, "u_point_size");

        glGenVertexArrays(1, &m_vertex_array);
        glBindVertexArray(m_vertex_array);

        // Upload the packed bytes as they are: no conversion on the CPU.
        glGenBuffers(1, &m_position_buffer);
        glBindBuffer(GL_ARRAY_BUFFER, m_position_buffer);
        glBufferData(
            GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cloud->positions.size()), cloud->positions.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(position_attribute);
        glVertexAttribPointer(position_attribute, 3, GL_UNSIGNED_SHORT, GL_TRUE, 0, nullptr);

        if(cloud->colors.empty())
        {
            glVertexAttrib3f(color_attribute, uncolored[0], uncolored[1], uncolored[2]);
        }
        else
        {
            glGenBuffers(1, &m_color_buffer);
            glBindBuffer(GL_ARRAY_BUFFER, m_color_buffer);
            glBufferData(
                GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cloud->colors.size()), cloud->colors.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(color_attribute);
            glVertexAttribPointer(color_attribute, 3, GL_UNSIGNED_BYTE, GL_TRUE, 0, nullptr);
        }
        glBindVertexArray(0);
        m_count = static_cast<GLsizei>(cloud->count);

        const Vec3 min{ .x = cloud->min[0], .y = cloud->min[1], .z = cloud->min[2] };
        const Vec3 max{ .x = cloud->max[0], .y = cloud->max[1], .z = cloud->max[2] };
        const auto size = max - min;
        // A flat axis has size 0; keep the matrix invertible.
        const auto nonzero = [](float s) { return s != 0 ? s : 1.0F; };
        m_model = scale_translate({ .x = nonzero(size.x), .y = nonzero(size.y), .z = nonzero(size.z) }, min);

        double css_width = 0;
        emscripten_get_element_css_size(m_selector.c_str(), &css_width, &m_css_height);
        const auto aspect = m_css_height > 0 ? static_cast<float>(css_width / m_css_height) : 1.0F;
        m_camera.emplace(min, max, aspect, m_options.up_is_negative_y);

        glEnable(GL_DEPTH_TEST);
        return true;
    }

    void PointCloudView::register_input()
    {
        const auto *target = m_selector.c_str();
        emscripten_set_mousedown_callback(target, this, false, &on_mouse);
        emscripten_set_mousemove_callback(target, this, false, &on_mouse);
        emscripten_set_mouseup_callback(target, this, false, &on_mouse);
        emscripten_set_mouseleave_callback(target, this, false, &on_mouse);
        emscripten_set_wheel_callback(target, this, false, &on_wheel);
        emscripten_set_touchstart_callback(target, this, false, &on_touch);
        emscripten_set_touchmove_callback(target, this, false, &on_touch);
        emscripten_set_touchend_callback(target, this, false, &on_touch);
        emscripten_set_touchcancel_callback(target, this, false, &on_touch);
    }

    bool PointCloudView::on_mouse(int event_type, const EmscriptenMouseEvent *event, void *self)
    {
        auto &view = *static_cast<PointCloudView *>(self);
        switch(event_type)
        {
            case EMSCRIPTEN_EVENT_MOUSEDOWN:
                // Left drag rotates; shift + left or middle drag pans. (Right
                // drag would open the browser's context menu.)
                if(event->button == 1 || (event->button == 0 && event->shiftKey))
                {
                    view.m_drag = Drag::pan;
                }
                else if(event->button == 0)
                {
                    view.m_drag = Drag::rotate;
                }
                return view.m_drag != Drag::none;
            case EMSCRIPTEN_EVENT_MOUSEMOVE:
            {
                const auto dx = static_cast<float>(event->movementX);
                const auto dy = static_cast<float>(event->movementY);
                const auto height = static_cast<float>(view.m_css_height);
                if(view.m_drag == Drag::rotate)
                {
                    view.m_camera->rotate(dx, dy, height);
                }
                else if(view.m_drag == Drag::pan)
                {
                    view.m_camera->pan(dx, dy, height);
                }
                return view.m_drag != Drag::none;
            }
            case EMSCRIPTEN_EVENT_MOUSEUP:
            case EMSCRIPTEN_EVENT_MOUSELEAVE: view.m_drag = Drag::none; return false;
            default: return false;
        }
    }

    bool PointCloudView::on_touch(int event_type, const EmscriptenTouchEvent *event, void *self)
    {
        auto &view = *static_cast<PointCloudView *>(self);
        const auto ended = event_type == EMSCRIPTEN_EVENT_TOUCHEND || event_type == EMSCRIPTEN_EVENT_TOUCHCANCEL;

        // Up to two fingers count. Lifted ones are still listed, as changed.
        std::array<Vec3, 2> fingers{};
        Touch touch;
        for(const auto &point : std::span{ event->touches }.first(static_cast<std::size_t>(event->numTouches)))
        {
            if(point.onTarget && !(ended && point.isChanged) && touch.fingers < fingers.size())
            {
                fingers.at(touch.fingers++) = {
                    .x = static_cast<float>(point.clientX),
                    .y = static_cast<float>(point.clientY),
                    .z = 0,
                };
            }
        }
        const auto [first, second] = fingers;
        const auto pinching = touch.fingers == 2;
        touch.x = pinching ? (first.x + second.x) / 2 : first.x;
        touch.y = pinching ? (first.y + second.y) / 2 : first.y;
        touch.spread = pinching ? std::hypot(second.x - first.x, second.y - first.y) : 0;

        // One finger rotates; two pan and pinch to zoom. When a finger is added
        // or lifted, only remember the new positions, so the view doesn't jump.
        if(event_type == EMSCRIPTEN_EVENT_TOUCHMOVE && touch.fingers == view.m_touch.fingers)
        {
            const auto dx = touch.x - view.m_touch.x;
            const auto dy = touch.y - view.m_touch.y;
            const auto height = static_cast<float>(view.m_css_height);
            if(pinching)
            {
                view.m_camera->pan(dx, dy, height);
                if(touch.spread > 0 && view.m_touch.spread > 0)
                {
                    // zoom() scales the distance by exp(amount / 1000).
                    view.m_camera->zoom(1000.0F * std::log(view.m_touch.spread / touch.spread));
                }
            }
            else if(touch.fingers == 1)
            {
                view.m_camera->rotate(dx, dy, height);
            }
        }
        view.m_touch = touch;
        return true; // no page scrolling or zooming, and no emulated mouse events
    }

    bool PointCloudView::on_wheel(int /*event_type*/, const EmscriptenWheelEvent *event, void *self)
    {
        auto &view = *static_cast<PointCloudView *>(self);
        // Normalize line/page deltas to roughly pixels.
        double delta = event->deltaY;
        if(event->deltaMode == DOM_DELTA_LINE)
        {
            delta *= 16;
        }
        else if(event->deltaMode == DOM_DELTA_PAGE)
        {
            delta *= 400;
        }
        view.m_camera->zoom(static_cast<float>(delta));
        return true; // keep the page from scrolling
    }

    void PointCloudView::schedule_frame()
    {
        m_frame_request = emscripten_request_animation_frame(&on_frame, this);
    }

    bool PointCloudView::on_frame(double time_ms, void *self)
    {
        auto &view = *static_cast<PointCloudView *>(self);
        view.draw_frame(time_ms);
        view.schedule_frame();
        return false; // single-shot request; schedule_frame() asks for the next
    }

    void PointCloudView::resize_canvas()
    {
        // Size the drawing buffer to the canvas's on-screen size in device
        // pixels. The bounding box includes the deck's CSS scaling, so the
        // image stays sharp at any window size.
        double css_width = 0;
        emscripten_get_element_css_size(m_selector.c_str(), &css_width, &m_css_height);
        const auto ratio = emscripten_get_device_pixel_ratio();
        const auto width = static_cast<int>(std::lround(css_width * ratio));
        const auto height = static_cast<int>(std::lround(m_css_height * ratio));
        if(width != m_width || height != m_height)
        {
            m_width = width;
            m_height = height;
            emscripten_set_canvas_element_size(m_selector.c_str(), width, height);
        }
    }

    void PointCloudView::draw_frame(double time_ms)
    {
        const auto seconds = m_last_frame_ms > 0 ? static_cast<float>((time_ms - m_last_frame_ms) / 1000.0) : 0.0F;
        m_last_frame_ms = time_ms;

        resize_canvas();
        if(m_width == 0 || m_height == 0)
        {
            return; // hidden, e.g. during a slide transition
        }
        m_camera->update(seconds, m_options.auto_rotate);

        emscripten_webgl_make_context_current(m_context);
        glViewport(0, 0, m_width, m_height);
        const auto background = m_background.value_or(std::array<float, 4>{ 0, 0, 0, 0 });
        glClearColor(background[0], background[1], background[2], background[3]);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        const auto aspect = static_cast<float>(m_width) / static_cast<float>(m_height);
        const auto mvp = multiply(multiply(m_camera->projection(aspect), m_camera->view()), m_model);
        glUseProgram(m_program);
        glUniformMatrix4fv(m_mvp_location, 1, GL_FALSE, mvp.data());
        glUniform1f(
            m_point_size_location, m_options.point_size * static_cast<float>(emscripten_get_device_pixel_ratio()));
        glBindVertexArray(m_vertex_array);
        glDrawArrays(GL_POINTS, 0, m_count);
        glBindVertexArray(0);
    }

} // namespace slides_md::render::webgl2
