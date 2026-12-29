// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#include "common/types.h"
#include "video_core/renderer_vulkan/host_passes/fsr2_camera.h"
#include "video_core/renderer_vulkan/vk_common.h"
#include "video_core/texture_cache/image.h"

struct FfxFsr2Context;

namespace Vulkan {
class Instance;
class Scheduler;
} // namespace Vulkan

namespace Vulkan::HostPasses {

/**
 * D1: AMD FSR 2, temporal upscaling.
 *
 * The game gives neither motion vectors nor jitter. The rasterizer reports the matrix its draws
 * share (NoteDraw), moves them by the frame's sub-pixel offset (Jitter) and hands the image over
 * before the interface is drawn (Capture). The motion is the camera's alone: things that move by
 * themselves have none. A frame that misses an input is left to the caller (Render returns
 * nothing).
 *
 * Everything but the settings and Status runs on the thread that records draws.
 */
class Fsr2Pass {
public:
    struct Settings {
        std::atomic_bool enable{false};
    };

    enum class State : u32 {
        Off,
        Active,
        Hdr,
        Smaller,
        NoCamera,
        CameraRelative,
        NoInterface,
        SizeMismatch,
        Unsupported,
    };

    Fsr2Pass(const Instance& instance, Scheduler& scheduler);
    ~Fsr2Pass();

    Settings settings;

    [[nodiscard]] bool IsEnabled() const {
        return settings.enable.load(std::memory_order_relaxed) &&
               state.load(std::memory_order_relaxed) != State::Unsupported;
    }

    /// Why FSR 2 is or is not used, for the settings panel (any thread).
    [[nodiscard]] const char* Status() const;

    /// The size of the last frame shown, which the main passes are recognised by.
    [[nodiscard]] bool IsRenderSize(u32 width, u32 height) const {
        return render_size.width == width && render_size.height == height;
    }

    /// Whether a recent frame shown was this image (its guest address).
    [[nodiscard]] bool IsShownImage(u64 image) const {
        return std::ranges::find(shown_images, image) != shown_images.end();
    }

    [[nodiscard]] vk::Format SceneViewFormat() const {
        return view_format;
    }

    /// Pixels this frame's draws are moved by, right and down.
    [[nodiscard]] std::pair<float, float> Jitter() const {
        return {jitter[0], jitter[1]};
    }

    void NoteDraw(u64 depth_target, const Camera::View& view) {
        vote.Add(depth_target, view);
    }

    /// The depth target of the frame's camera, when the interface may start now and this is the
    /// first time it does.
    [[nodiscard]] std::optional<u64> WantsCapture();

    /// Takes the inputs. Both views are in eShaderReadOnlyOptimal or the given depth layout.
    void Capture(vk::CommandBuffer cmdbuf, u64 frame_image, vk::ImageView color,
                 vk::ImageView depth, vk::ImageLayout depth_layout);

    struct FrameInfo {
        u64 image;          ///< the finished frame, as given to Capture
        vk::ImageView view; ///< in eShaderReadOnlyOptimal
        vk::Format format;  ///< of the view
        bool srgb_encoded;  ///< the view returns encoded colour
        bool hdr;           ///< the frame or the output is HDR
        vk::Extent2D size;
        vk::Extent2D output_size;
        bool sharpen;
        float rcas_attenuation;
    };

    /// Ends the frame. Returns the upscaled image, or nothing when an input was missing.
    std::optional<vk::ImageView> Render(vk::CommandBuffer cmdbuf, const FrameInfo& frame);

private:
    struct Target {
        VideoCore::UniqueImage image;
        vk::UniqueImageView view;
    };
    struct Pass {
        vk::UniqueDescriptorSetLayout set_layout;
        vk::UniquePipelineLayout layout;
        vk::UniquePipeline pipeline;
    };

    State Dispatch(vk::CommandBuffer cmdbuf, const FrameInfo& frame);
    void Compose(vk::CommandBuffer cmdbuf, const FrameInfo& frame);
    bool CreateContext(vk::Extent2D input_size, vk::Extent2D output_size);
    void DestroyContext();
    void CreateTarget(Target& target, vk::Extent2D size, vk::Format format, const char* name);
    Pass CreatePass(std::span<const u32> code, u32 num_textures, u32 num_images,
                    u32 push_constant_size, const char* name);
    void NextFrame(State result, u32 output_width);

    const Instance& instance;
    Scheduler& scheduler;

    vk::UniqueSampler sampler;
    Pass inputs_pass;
    Pass compose_pass;
    Target color;
    Target depth;
    Target motion;
    Target upscaled;
    Target composed;

    std::unique_ptr<FfxFsr2Context> context;
    std::unique_ptr<u8[]> scratch;
    vk::Extent2D context_input{};
    vk::Extent2D context_output{};
    /// AMD's backend reuses its descriptors and constants after four dispatches.
    std::array<u64, 4> dispatch_ticks{};
    u32 num_dispatches{};

    std::array<u64, 4> shown_images{};
    u32 num_shown{};
    vk::Extent2D render_size{};
    vk::Format view_format{};
    bool srgb_encoded{};
    std::array<float, 2> jitter{};
    s32 jitter_index{};

    Camera::Vote vote;
    struct Captured {
        u64 image;
        Camera::Properties camera;
        bool reset;
    };
    std::optional<Captured> captured;
    State missing{State::NoInterface}; ///< why nothing was captured
    struct Previous {
        Camera::View view;
        Camera::Properties camera;
    };
    std::optional<Previous> current_view;
    std::optional<Previous> previous_view;
    std::chrono::steady_clock::time_point last_frame{};
    std::atomic<State> state{State::Off};
};

} // namespace Vulkan::HostPasses
