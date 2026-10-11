#include "render/math.hpp"
#include "render/orbit_camera.hpp"

#include <doctest/doctest.h>

#include <cmath>

using slides_md::render::Mat4;
using slides_md::render::OrbitCamera;
using slides_md::render::Vec3;

namespace
{

    // Projects a world point to normalized device coordinates.
    Vec3 to_ndc(const OrbitCamera &camera, float aspect, Vec3 point)
    {
        const Mat4 view_projection = slides_md::render::multiply(camera.projection(aspect), camera.view());
        return slides_md::render::transform_point(view_projection, point);
    }

    bool inside_view(Vec3 ndc)
    {
        return std::abs(ndc.x) <= 1 && std::abs(ndc.y) <= 1 && std::abs(ndc.z) <= 1;
    }

} // namespace

TEST_CASE("matrix product and transform_point")
{
    const auto m = slides_md::render::scale_translate({ .x = 2, .y = 3, .z = 4 }, { .x = 1, .y = 1, .z = 1 });
    CHECK(slides_md::render::transform_point(m, { .x = 1, .y = 1, .z = 1 }) == Vec3{ .x = 3, .y = 4, .z = 5 });
    CHECK(slides_md::render::multiply(slides_md::render::identity(), m) == m);
}

TEST_CASE("the initial camera frames the whole box")
{
    const Vec3 min{ .x = -100, .y = -50, .z = 400 };
    const Vec3 max{ .x = 100, .y = 50, .z = 600 };
    for(const bool camera_frame : { false, true })
    {
        CAPTURE(camera_frame);
        for(const float aspect : { 0.5F, 16.0F / 9.0F })
        {
            CAPTURE(aspect);
            const OrbitCamera camera(min, max, aspect, camera_frame);
            for(const auto x : { min.x, max.x })
            {
                for(const auto y : { min.y, max.y })
                {
                    for(const auto z : { min.z, max.z })
                    {
                        CHECK(inside_view(to_ndc(camera, aspect, { .x = x, .y = y, .z = z })));
                    }
                }
            }
            // The center of the box is in the center of the view.
            const auto center = to_ndc(camera, aspect, camera.target());
            CHECK(center.x == doctest::Approx(0).epsilon(1e-4));
            CHECK(center.y == doctest::Approx(0).epsilon(1e-4));
        }
    }
}

TEST_CASE("camera-frame data is viewed from the sensor side, with y down")
{
    const OrbitCamera camera({ .x = -1, .y = -1, .z = 4 }, { .x = 1, .y = 1, .z = 6 }, 1, true);
    CHECK(camera.eye().z < 4);
    // A point with larger y appears lower on screen.
    CHECK(to_ndc(camera, 1, { .x = 0, .y = 1, .z = 5 }).y < 0);
    // ... and larger x still appears to the right, as seen by the sensor.
    CHECK(to_ndc(camera, 1, { .x = 1, .y = 0, .z = 5 }).x > 0);
}

TEST_CASE("input is applied gradually and settles")
{
    OrbitCamera camera({ .x = -1, .y = -1, .z = -1 }, { .x = 1, .y = 1, .z = 1 }, 1, false);
    const auto start = camera.eye();
    const auto distance = [&] { return slides_md::render::length(camera.eye() - camera.target()); };
    const auto start_distance = distance();

    camera.zoom(500); // zoom out
    camera.update(1.0F / 60, false);
    CHECK(distance() > start_distance);
    for(int i = 0; i < 600; ++i)
    {
        camera.update(1.0F / 60, false);
    }
    CHECK(distance() == doctest::Approx(start_distance * std::exp(0.5F)).epsilon(1e-3));

    camera.rotate(100, 0, 400);
    for(int i = 0; i < 600; ++i)
    {
        camera.update(1.0F / 60, false);
    }
    // A quarter turn around the up axis, at the same height.
    CHECK(camera.eye().y == doctest::Approx(start.y).epsilon(1e-4));
    CHECK(std::abs(camera.eye().x) == doctest::Approx(distance()).epsilon(1e-3));
}
