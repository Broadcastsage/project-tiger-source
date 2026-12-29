// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// What FSR 2 is told about the game's camera (host_passes/fsr2_camera.h), on made-up cameras.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "video_core/renderer_vulkan/host_passes/fsr2_camera.h"

using namespace Vulkan::HostPasses::Camera;
using Vec3 = std::array<double, 3>;

static bool Near(double a, double b, double tolerance) {
    return std::abs(a - b) <= tolerance;
}

// A camera turned by `yaw` about the vertical (z) axis; clip z = alpha * w + beta.
static Matrix MakeCamera(Vec3 eye, double yaw, double fov_y, double aspect, double alpha,
                         double beta) {
    const double focal = 1.0 / std::tan(fov_y / 2);
    const Vec3 forward{std::cos(yaw), std::sin(yaw), 0}, right{std::sin(yaw), -std::cos(yaw), 0},
        up{0, 0, 1};
    const auto along = [&](Vec3 axis) {
        return -(axis[0] * eye[0] + axis[1] * eye[1] + axis[2] * eye[2]);
    };
    Matrix m{};
    for (u32 c = 0; c < 3; ++c) {
        m[c * 4] = float(right[c] * focal / aspect);
        m[c * 4 + 1] = float(up[c] * focal);
        m[c * 4 + 2] = float(forward[c] * alpha);
        m[c * 4 + 3] = float(forward[c]);
    }
    m[12] = float(along(right) * focal / aspect);
    m[13] = float(along(up) * focal);
    m[14] = float(along(forward) * alpha + beta);
    m[15] = float(along(forward));
    return m;
}

static std::array<double, 4> Transform(const Matrix& m, std::array<double, 4> p) {
    std::array<double, 4> out{};
    for (u32 c = 0; c < 4; ++c) {
        for (u32 r = 0; r < 4; ++r) {
            out[r] += double(m[c * 4 + r]) * p[c];
        }
    }
    return out;
}

static void CheckDescription(double alpha, double beta, DepthRange range, double near_plane) {
    const Vec3 eye{120, -340, 25};
    const View view{MakeCamera(eye, 0.7, 0.9, 16.0 / 9, alpha, beta), range};
    const auto camera = Describe(view);
    assert(camera);
    for (u32 i = 0; i < 3; ++i) {
        assert(Near(camera->eye[i], eye[i], 1e-2));
    }
    assert(Near(camera->forward[0], std::cos(0.7), 1e-5));
    assert(Near(camera->fov_y, 0.9, 1e-5));
    assert(Near(camera->near_plane, near_plane, near_plane * 1e-3));
    assert(!EyeIsOrigin(*camera));

    // The depth of a point 40 units ahead gives those 40 units back, as the shader does it.
    const std::array<double, 4> point{eye[0] + 40 * std::cos(0.7), eye[1] + 40 * std::sin(0.7),
                                      eye[2], 1};
    const auto clip = Transform(view.world_to_clip, point);
    const double stored = range.offset + range.scale * clip[2] / clip[3];
    assert(Near(camera->depth_slope / (stored - camera->depth_far), 40, 0.1));
}

int main() {
    // Near 0.1, in the depth conventions a game may use.
    CheckDescription(0, 0.1, {1, 0}, 0.1);                 // reversed, infinite
    CheckDescription(-1, 0.2, {0.5f, 0.5f}, 0.1);          // the same from a [-w, w] clip space
    CheckDescription(1.0001, -0.10001, {1, 0}, 0.1);       // 0 near, 1 at 1000
    CheckDescription(1.0002, -0.20002, {0.5f, 0.5f}, 0.1); // the same from [-w, w]

    // A still point is found where the previous frame drew it.
    const auto current = MakeCamera({500, 80, 12}, 0.40, 1.0, 16.0 / 9, 0, 0.1);
    const auto previous = MakeCamera({499.7, 80.2, 12.05}, 0.37, 1.0, 16.0 / 9, 0, 0.1);
    const auto reprojection = ReprojectionMatrix(current, previous);
    assert(reprojection);
    for (const double ahead : {1.0, 10.0, 300.0}) {
        for (const double side : {-0.3, 0.0, 0.25}) {
            const std::array<double, 4> point{500 + ahead * std::cos(0.4 + side),
                                              80 + ahead * std::sin(0.4 + side), 12.5, 1};
            const auto now = Transform(current, point);
            const auto then = Transform(previous, point);
            const auto found =
                Transform(*reprojection, {now[0] / now[3], now[1] / now[3], now[2] / now[3], 1});
            assert(Near(found[0] / found[3], then[0] / then[3], 2e-4));
            assert(Near(found[1] / found[3], then[1] / then[3], 2e-4));
        }
    }
    // A camera that does not move gives no motion.
    const auto still = ReprojectionMatrix(current, current);
    for (u32 i = 0; i < 16; ++i) {
        assert(Near((*still)[i], i % 5 == 0 ? 1 : 0, 1e-4));
    }

    // Not a camera, or one whose position is unknown.
    const Matrix flat{0.1f, 0, 0, 0, 0, 0.1f, 0, 0, 0, 0, 0.01f, 0, 0, 0, 0, 1};
    assert(!Describe({flat, {1, 0}}));
    assert(!Describe({Matrix{}, {1, 0}}));
    Matrix broken = current;
    broken[5] = NAN;
    assert(!Describe({broken, {1, 0}}));
    assert(!ReprojectionMatrix(Matrix{}, current));
    const auto relative = Describe({MakeCamera({0, 0, 0}, 0.4, 1, 1, 0, 0.1), {1, 0}});
    assert(relative && EyeIsOrigin(*relative));

    // The view more than half of the draws use wins; a tie or a crowd gives nothing.
    Vote vote;
    assert(!vote.Winner());
    const View world{current, {1, 0}}, weapon{previous, {1, 0}};
    vote.Add(1, world);
    vote.Add(1, weapon);
    assert(!vote.Winner());
    vote.Add(1, world);
    assert(vote.Winner() && vote.Winner()->view == world && vote.Winner()->count == 2);
    vote.Add(2, world); // another depth target
    assert(!vote.Winner());
    vote.Clear();
    assert(!vote.Winner());

    std::puts("fsr2_camera: ok");
    return 0;
}
