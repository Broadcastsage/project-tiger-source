// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <array>
#include <cmath>
#include <cstring>
#include <optional>
#include <vector>

#include "common/types.h"

/// The camera behind a frame, worked out from the matrix its draws share (HostPasses::Fsr2Pass).
/// Matrices are 16 floats, column after column: clip[r] = sum over c of m[c * 4 + r] * p[c].
namespace Vulkan::HostPasses::Camera {

using Matrix = std::array<float, 16>;
using MatrixD = std::array<double, 16>;

/// Stored depth = offset + scale * (clip z / clip w), as the host viewport maps it.
struct DepthRange {
    float scale;
    float offset;

    bool operator==(const DepthRange&) const = default;
};

struct View {
    Matrix world_to_clip;
    DepthRange depth;

    bool operator==(const View&) const = default;
};

inline MatrixD Multiply(const MatrixD& a, const MatrixD& b) {
    MatrixD out{};
    for (u32 c = 0; c < 4; ++c) {
        for (u32 r = 0; r < 4; ++r) {
            for (u32 k = 0; k < 4; ++k) {
                out[c * 4 + r] += a[k * 4 + r] * b[c * 4 + k];
            }
        }
    }
    return out;
}

inline MatrixD Widen(const Matrix& m) {
    MatrixD out;
    for (u32 i = 0; i < 16; ++i) {
        out[i] = m[i];
    }
    return out;
}

inline std::optional<MatrixD> Invert(const MatrixD& m) {
    // Gauss-Jordan with partial pivoting.
    double a[4][8]{};
    for (u32 r = 0; r < 4; ++r) {
        for (u32 c = 0; c < 4; ++c) {
            a[r][c] = m[c * 4 + r];
        }
        a[r][4 + r] = 1.0;
    }
    for (u32 col = 0; col < 4; ++col) {
        u32 pivot = col;
        for (u32 r = col + 1; r < 4; ++r) {
            if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
                pivot = r;
            }
        }
        if (!(std::abs(a[pivot][col]) > 1e-12)) {
            return std::nullopt;
        }
        std::swap(a[pivot], a[col]);
        const double inverse = 1.0 / a[col][col];
        for (double& value : a[col]) {
            value *= inverse;
        }
        for (u32 r = 0; r < 4; ++r) {
            const double factor = a[r][col];
            if (r != col && factor != 0.0) {
                for (u32 c = 0; c < 8; ++c) {
                    a[r][c] -= factor * a[col][c];
                }
            }
        }
    }
    MatrixD out;
    for (u32 r = 0; r < 4; ++r) {
        for (u32 c = 0; c < 4; ++c) {
            out[c * 4 + r] = a[r][4 + c];
        }
    }
    return out;
}

struct Properties {
    std::array<double, 3> eye;     ///< in the space the matrix starts from
    std::array<double, 3> forward; ///< unit vector
    double near_plane;             ///< clip w at the near end of the depth range
    double fov_y;                  ///< radians
    /// Stored depth = depth_far + depth_slope / clip w.
    double depth_far;
    double depth_slope;
};

/// Nothing when the matrix is not a perspective projection of a world with a camera in it.
inline std::optional<Properties> Describe(const View& view) {
    const MatrixD m = Widen(view.world_to_clip);
    for (const double value : m) {
        if (!std::isfinite(value)) {
            return std::nullopt;
        }
    }
    const auto row = [&](u32 r) { return std::array{m[r], m[4 + r], m[8 + r]}; };
    const auto dot = [](const std::array<double, 3>& a, const std::array<double, 3>& b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    const auto y = row(1), z = row(2), w = row(3);
    const double w_length2 = dot(w, w);
    if (w_length2 < 1e-12) {
        return std::nullopt; // orthographic: clip w is a constant
    }

    Properties out;
    const double w_length = std::sqrt(w_length2);
    out.forward = {w[0] / w_length, w[1] / w_length, w[2] / w_length};

    // Clip z is alpha * clip w + beta when the near and far planes face the camera.
    const double alpha = dot(z, w) / w_length2;
    for (u32 i = 0; i < 3; ++i) {
        if (std::abs(z[i] - alpha * w[i]) > 1e-4 * w_length) {
            return std::nullopt;
        }
    }
    const double beta = m[14] - alpha * m[15];
    out.depth_far = view.depth.offset + view.depth.scale * alpha;
    out.depth_slope = view.depth.scale * beta;
    if (out.depth_slope == 0.0) {
        return std::nullopt;
    }
    // Stored depth is kept in 0..1, and is nearest at the end the slope points to.
    const double near_depth = out.depth_slope > 0.0 ? 1.0 : 0.0;
    out.near_plane = out.depth_slope / (near_depth - out.depth_far);
    if (!(out.near_plane > 0.0) || !std::isfinite(out.near_plane)) {
        return std::nullopt;
    }

    // tan(fov / 2) is the length of the w row over that of the y row without its part along it.
    const double y_along = dot(y, w) / w_length2;
    const std::array y_up{y[0] - y_along * w[0], y[1] - y_along * w[1], y[2] - y_along * w[2]};
    const double y_length = std::sqrt(dot(y_up, y_up));
    if (y_length < 1e-9) {
        return std::nullopt;
    }
    out.fov_y = 2.0 * std::atan(w_length / y_length);

    // The eye is the one point clip x, y and w are all zero at.
    MatrixD planes = m;
    planes[2] = planes[6] = planes[10] = 0.0;
    planes[14] = 1.0;
    const auto inverse = Invert(planes);
    if (!inverse) {
        return std::nullopt;
    }
    out.eye = {(*inverse)[8], (*inverse)[9], (*inverse)[10]};
    return out;
}

/// A world the camera is always the origin of does not tell how the camera moved.
inline bool EyeIsOrigin(const Properties& camera) {
    const auto& e = camera.eye;
    return std::sqrt(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]) < camera.near_plane;
}

/// Takes this frame's clip position of a point that does not move to the previous frame's.
inline std::optional<Matrix> ReprojectionMatrix(const Matrix& current, const Matrix& previous) {
    const auto inverse = Invert(Widen(current));
    if (!inverse) {
        return std::nullopt;
    }
    const MatrixD product = Multiply(Widen(previous), *inverse);
    Matrix out;
    for (u32 i = 0; i < 16; ++i) {
        out[i] = static_cast<float>(product[i]);
    }
    return out;
}

/// Counts which view the draws of a frame share. Several passes of a frame use other matrices
/// (a first-person weapon, a sky), so the frame's camera is the view more than half of them use.
class Vote {
public:
    void Clear() {
        entries.clear();
        total = 0;
    }

    void Add(u64 depth_target, const View& view) {
        ++total;
        for (Entry& entry : entries) {
            if (entry.depth_target == depth_target && entry.view == view) {
                ++entry.count;
                return;
            }
        }
        if (entries.size() < MaxEntries) {
            entries.push_back({depth_target, 1, view});
        }
    }

    struct Entry {
        u64 depth_target;
        u32 count;
        View view;
    };

    std::optional<Entry> Winner() const {
        for (const Entry& entry : entries) {
            if (entry.count * 2 > total) {
                return entry;
            }
        }
        return std::nullopt;
    }

private:
    static constexpr size_t MaxEntries = 64;

    std::vector<Entry> entries;
    u32 total{};
};

} // namespace Vulkan::HostPasses::Camera
