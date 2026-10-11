#pragma once

// Minimal 3D math for the point cloud renderers: just what a camera needs.
// Matrices are column-major (m[column * 4 + row]), as OpenGL expects.

#include <array>
#include <cmath>

namespace slides_md::render
{

    struct Vec3
    {
        float x = 0;
        float y = 0;
        float z = 0;

        friend constexpr Vec3 operator+(Vec3 a, Vec3 b)
        {
            return { .x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z };
        }

        friend constexpr Vec3 operator-(Vec3 a, Vec3 b)
        {
            return { .x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z };
        }

        friend constexpr Vec3 operator*(Vec3 a, float s)
        {
            return { .x = a.x * s, .y = a.y * s, .z = a.z * s };
        }

        friend constexpr bool operator==(Vec3 a, Vec3 b) = default;
    };

    [[nodiscard]] constexpr float dot(Vec3 a, Vec3 b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    [[nodiscard]] constexpr Vec3 cross(Vec3 a, Vec3 b)
    {
        return { .x = a.y * b.z - a.z * b.y, .y = a.z * b.x - a.x * b.z, .z = a.x * b.y - a.y * b.x };
    }

    [[nodiscard]] inline float length(Vec3 v)
    {
        return std::sqrt(dot(v, v));
    }

    [[nodiscard]] inline Vec3 normalize(Vec3 v)
    {
        const auto len = length(v);
        return len > 0 ? v * (1.0F / len) : v;
    }

    using Mat4 = std::array<float, 16>;

    [[nodiscard]] constexpr Mat4 identity()
    {
        return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    }

    [[nodiscard]] constexpr Mat4 multiply(const Mat4 &a, const Mat4 &b)
    {
        Mat4 out{};
        for(std::size_t column = 0; column < 4; ++column)
        {
            for(std::size_t row = 0; row < 4; ++row)
            {
                float sum = 0;
                for(std::size_t k = 0; k < 4; ++k)
                {
                    sum += a.at(k * 4 + row) * b.at(column * 4 + k);
                }
                out.at(column * 4 + row) = sum;
            }
        }
        return out;
    }

    // Maps a point through `m` (w = 1) and divides by the resulting w.
    [[nodiscard]] constexpr Vec3 transform_point(const Mat4 &m, Vec3 p)
    {
        const auto row = [&](std::size_t r) {
            return m.at(r) * p.x + m.at(4 + r) * p.y + m.at(8 + r) * p.z + m.at(12 + r);
        };
        const auto w = row(3);
        return { .x = row(0) / w, .y = row(1) / w, .z = row(2) / w };
    }

    // Scales each axis by `scale`, then translates by `offset`.
    [[nodiscard]] constexpr Mat4 scale_translate(Vec3 scale, Vec3 offset)
    {
        return { scale.x, 0, 0, 0, 0, scale.y, 0, 0, 0, 0, scale.z, 0, offset.x, offset.y, offset.z, 1 };
    }

    // Right-handed view matrix: the camera at `eye` looks at `target`.
    [[nodiscard]] inline Mat4 look_at(Vec3 eye, Vec3 target, Vec3 up)
    {
        const auto forward = normalize(target - eye);
        const auto right = normalize(cross(forward, up));
        const auto true_up = cross(right, forward);
        return {
            right.x,          true_up.x,          -forward.x,        0, //
            right.y,          true_up.y,          -forward.y,        0, //
            right.z,          true_up.z,          -forward.z,        0, //
            -dot(right, eye), -dot(true_up, eye), dot(forward, eye), 1,
        };
    }

    // OpenGL-style projection to clip space with depth in [-1, 1].
    [[nodiscard]] inline Mat4 perspective(float vertical_fov_radians, float aspect, float near, float far)
    {
        const auto f = 1.0F / std::tan(vertical_fov_radians / 2);
        const auto depth = near - far;
        return {
            f / aspect, 0, 0,
            0, //
            0,          f, 0,
            0, //
            0,          0, (far + near) / depth,
            -1, //
            0,          0, 2 * far * near / depth,
            0,
        };
    }

} // namespace slides_md::render
