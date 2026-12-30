#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cmath>
#include <cstdlib>
#include <stdexcept>
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/Point.hpp"
#include "slic3r/GUI/Camera.hpp"
#include "slic3r/GUI/OpenAxisCameraMath.hpp"
#include "slic3r/GUI/OpenAxisGuard.hpp"

using namespace Slic3r;
using Slic3r::GUI::Camera;

namespace {

constexpr double HEIGHT = 800.0;
constexpr double FOV = 0.7;
constexpr double EXTENT = 0.5; // Deliberately exceeds the native mouse zoom limit.

BoundingBoxf3 test_scene() { return BoundingBoxf3(Vec3d(-10, -10, 0), Vec3d(10, 10, 20)); }

void set_up(Camera& camera, Camera::EType type)
{
    camera.set_scene_box(test_scene());
    camera.set_viewport(0, 0, 1200, 800);
    camera.set_type(type);
}

// Look straight down at (0, 0, 10) from the given height above it.
void look_externally(Camera& camera, double depth)
{
    const Vec3d target(0, 0, 10);
    const double zoom = camera.get_type() == Camera::EType::Perspective ? HEIGHT / (2 * depth * std::tan(FOV / 2)) : HEIGHT / EXTENT;
    camera.set_external_view(target + depth * Vec3d::UnitZ(), target, Vec3d::UnitY(), zoom);
}

// Size on screen of something at the target.
double scale_at_target(Camera& camera)
{
    const double yy = camera.get_projection_matrix()(1, 1);
    return camera.get_type() == Camera::EType::Perspective ? yy / camera.get_distance() : yy;
}

} // namespace

TEST_CASE("External camera views survive projection updates", "[Camera]")
{
    const auto type = GENERATE(Camera::EType::Perspective, Camera::EType::Ortho);
    const BoundingBoxf3 scene = test_scene();
    Camera camera;
    set_up(camera, type);
    for (double depth : {200.0, 30.0, 2.0, 0.1}) {
        look_externally(camera, depth);
        const auto view = camera.get_view_matrix();
        for (int redraw = 0; redraw < 3; ++redraw) {
            camera.apply_projection(scene);
            REQUIRE(camera.get_view_matrix().matrix().isApprox(view.matrix(), 1e-10));
            const double yy = camera.get_projection_matrix()(1, 1);
            const double actual = type == Camera::EType::Perspective ? 2 * std::atan(1 / yy) : 2 / yy;
            REQUIRE(std::abs(actual - (type == Camera::EType::Perspective ? FOV : EXTENT)) < 1e-10);
            REQUIRE(camera.get_near_z() > 0);
            REQUIRE(camera.get_far_z() > camera.get_near_z());
        }
    }
}

TEST_CASE("Native camera commands leave an external view", "[Camera]")
{
    using Command = void (*)(Camera&);
    const Command turns[] = {
        [](Camera& c) { c.select_view("iso"); },
        [](Camera& c) { c.select_view("top"); },
        [](Camera& c) { c.select_view("front"); },
        [](Camera& c) { c.select_view("plate"); },
        [](Camera& c) { c.set_rotation(Transform3d::Identity()); },
        [](Camera& c) { c.rotate_on_sphere(0.3, -0.3, true); },
        [](Camera& c) { c.rotate_on_sphere_with_target(0.3, -0.3, true, Vec3d(0, 0, 10)); },
        [](Camera& c) { c.rotate_local_around_target(Vec3d(0.3, 0.2, 0)); },
        [](Camera& c) { c.rotate_local_with_target(Vec3d(0.3, 0.2, 0), Vec3d(0, 0, 10)); },
        [](Camera& c) { c.set_target(Vec3d(0, 0, 10)); },
        [](Camera& c) { c.select_next_type(); },
    };
    const auto type = GENERATE(Camera::EType::Perspective, Camera::EType::Ortho);
    const BoundingBoxf3 scene = test_scene();
    Camera camera;
    set_up(camera, type);
    for (double depth : {200.0, 30.0, 2.0, 0.1}) {
        for (const Command turn : turns) {
            camera.set_type(type);
            look_externally(camera, depth);
            camera.apply_projection(scene);
            const double scale = scale_at_target(camera);
            turn(camera);
            // The projection follows at once, not only with the next frame. The "plate" view rounds
            // sqrt(0.5) to 0.707, so its distance is 0.015% short until then.
            if (camera.get_type() == type)
                REQUIRE(std::abs(scale_at_target(camera) / scale - 1) < (turn == turns[3] ? 1e-3 : 1e-6));
            camera.apply_projection(scene);
            // The eye is outside the scene again, and the target has kept its place and size.
            REQUIRE(camera.get_near_z() >= Camera::FrustrumMinNearZ);
            REQUIRE((camera.get_target() - Vec3d(0, 0, 10)).norm() < 1e-6);
            REQUIRE(std::abs(scale_at_target(camera) / scale - 1) < 1e-6);
        }
        camera.set_type(type);
        look_externally(camera, depth);
        camera.update_zoom(-1.0);
        camera.apply_projection(scene);
        REQUIRE(camera.get_near_z() >= Camera::FrustrumMinNearZ);

        // Fitting the scene gives the view of a camera that was never moved externally.
        Camera fresh;
        set_up(fresh, type);
        fresh.select_view("top");
        fresh.zoom_to_box(scene);
        fresh.apply_projection(scene);
        look_externally(camera, depth);
        camera.zoom_to_box(scene);
        camera.apply_projection(scene);
        REQUIRE(camera.get_view_matrix().matrix().isApprox(fresh.get_view_matrix().matrix(), 1e-8));
        REQUIRE(camera.get_projection_matrix().matrix().isApprox(fresh.get_projection_matrix().matrix(), 1e-8));
    }
}

TEST_CASE("A depth buffer value converts back to the distance from the eye", "[Camera]")
{
    const auto type = GENERATE(Camera::EType::Perspective, Camera::EType::Ortho);
    Camera camera;
    set_up(camera, type);
    for (double depth : {200.0, 30.0, 2.0}) {
        look_externally(camera, depth);
        camera.apply_projection(test_scene());
        const Matrix4d projection = camera.get_projection_matrix().matrix();
        for (double part : {0.1, 0.5, 0.9}) {
            const double expected = camera.get_near_z() + part * (camera.get_far_z() - camera.get_near_z());
            const Vec4d clip = projection * Vec4d(0, 0, -expected, 1);
            const double window = (clip.z() / clip.w() + 1) / 2;
            REQUIRE(std::abs(Slic3r::GUI::OpenAxisCameraMath::eye_depth(projection, window) / expected - 1) < 1e-6);
        }
    }
}

TEST_CASE("Exceptions in the navigation do not reach the application", "[OpenAxis]")
{
    using Slic3r::GUI::openaxis_guarded;
    bool called = false;
    REQUIRE(openaxis_guarded("test", [&] { called = true; }));
    REQUIRE(called);
    REQUIRE_FALSE(openaxis_guarded("test", [] { throw std::runtime_error("expected by the test"); }));
    REQUIRE_FALSE(openaxis_guarded("test", [] { throw 1; }));
}

#ifdef SLIC3R_OPENAXIS
TEST_CASE("Loading a camera view takes its distance along", "[Camera]")
{
    const auto type = GENERATE(Camera::EType::Perspective, Camera::EType::Ortho);
    const BoundingBoxf3 scene = test_scene();
    Camera external;
    set_up(external, type);
    look_externally(external, 2.0);
    Camera native;
    set_up(native, type);
    native.select_view("top");

    Camera loaded;
    loaded.set_type(type);
    for (Camera* source : {&external, &native, &external}) {
        source->apply_projection(scene);
        loaded.load_camera_view(*source);
        loaded.apply_projection(scene);
        REQUIRE(std::abs(loaded.get_distance() - source->get_distance()) < 1e-8);
        REQUIRE(loaded.get_view_matrix().matrix().isApprox(source->get_view_matrix().matrix(), 1e-10));
        REQUIRE(loaded.get_projection_matrix().matrix().isApprox(source->get_projection_matrix().matrix(), 1e-10));
    }
}
#endif
