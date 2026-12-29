// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <cfloat>
#include <vector>

#include "common/assert.h"
#include "common/logging/log.h"
#include "video_core/host_shaders/fsr2_compose_comp.h"
#include "video_core/host_shaders/fsr2_inputs_comp.h"
#include "video_core/renderer_vulkan/host_passes/fsr2_pass.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_platform.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"

#include <ffx_fsr2.h>
#include <vk/ffx_fsr2_vk.h>

namespace Vulkan::HostPasses {

namespace {

struct InputsConstants {
    Camera::Matrix current_to_previous;
    std::array<float, 2> jitter;
    float depth_far;
    float depth_slope;
    float depth_scale;
    float depth_offset;
    float near_plane;
    u32 srgb_encoded;
};

constexpr vk::ImageSubresourceRange ColorRange = {
    .aspectMask = vk::ImageAspectFlagBits::eColor,
    .levelCount = 1,
    .layerCount = 1,
};

vk::ImageMemoryBarrier2 ToGeneral(vk::Image image) {
    // The old contents are never kept.
    return {
        .srcStageMask = vk::PipelineStageFlagBits2::eAllCommands,
        .srcAccessMask = vk::AccessFlagBits2::eShaderStorageWrite,
        .dstStageMask = vk::PipelineStageFlagBits2::eComputeShader,
        .dstAccessMask = vk::AccessFlagBits2::eShaderStorageWrite,
        .oldLayout = vk::ImageLayout::eUndefined,
        .newLayout = vk::ImageLayout::eGeneral,
        .image = image,
        .subresourceRange = ColorRange,
    };
}

vk::ImageMemoryBarrier2 ToRead(vk::Image image) {
    return {
        .srcStageMask = vk::PipelineStageFlagBits2::eComputeShader,
        .srcAccessMask = vk::AccessFlagBits2::eShaderStorageWrite,
        .dstStageMask = vk::PipelineStageFlagBits2::eAllCommands,
        .dstAccessMask = vk::AccessFlagBits2::eShaderRead,
        .oldLayout = vk::ImageLayout::eGeneral,
        .newLayout = vk::ImageLayout::eShaderReadOnlyOptimal,
        .image = image,
        .subresourceRange = ColorRange,
    };
}

void Barrier(vk::CommandBuffer cmdbuf, std::span<const vk::ImageMemoryBarrier2> barriers) {
    cmdbuf.pipelineBarrier2({
        .imageMemoryBarrierCount = static_cast<u32>(barriers.size()),
        .pImageMemoryBarriers = barriers.data(),
    });
}

u32 Groups(u32 pixels) {
    return (pixels + 7) / 8;
}

} // Anonymous namespace

Fsr2Pass::Fsr2Pass(const Instance& instance_, Scheduler& scheduler_)
    : instance{instance_}, scheduler{scheduler_} {}

Fsr2Pass::~Fsr2Pass() {
    DestroyContext();
}

const char* Fsr2Pass::Status() const {
    switch (state.load(std::memory_order_relaxed)) {
    case State::Off:
        return "Off.";
    case State::Active:
        return "Active.";
    case State::Hdr:
        return "Not used: HDR output.";
    case State::Smaller:
        return "Not used: the window is smaller than the game's image.";
    case State::NoCamera:
        return "Not used: no camera found in this frame.";
    case State::CameraRelative:
        return "Not used: the camera's movement could not be read.";
    case State::NoInterface:
        return "Not used: the image before the interface was not found.";
    case State::SizeMismatch:
        return "Not used: the game's image has just changed size.";
    case State::Unsupported:
        return "Not available on this graphics device.";
    }
    return "";
}

std::optional<u64> Fsr2Pass::WantsCapture() {
    if (captured) {
        return std::nullopt;
    }
    const auto winner = vote.Winner();
    if (!winner) {
        missing = State::NoCamera;
        return std::nullopt;
    }
    const auto camera = Camera::Describe(winner->view);
    if (!camera) {
        missing = State::NoCamera;
        return std::nullopt;
    }
    if (Camera::EyeIsOrigin(*camera)) {
        missing = State::CameraRelative;
        return std::nullopt;
    }
    current_view = Previous{winner->view, *camera};
    return winner->depth_target;
}

void Fsr2Pass::Capture(vk::CommandBuffer cmdbuf, u64 frame_image, vk::ImageView color_view,
                       vk::ImageView depth_view, vk::ImageLayout depth_layout) {
    if (!inputs_pass.pipeline) {
        const vk::Device device = instance.GetDevice();
        sampler = Check<"create fsr2 sampler">(device.createSamplerUnique({
            .magFilter = vk::Filter::eLinear,
            .minFilter = vk::Filter::eLinear,
            .addressModeU = vk::SamplerAddressMode::eClampToEdge,
            .addressModeV = vk::SamplerAddressMode::eClampToEdge,
            .addressModeW = vk::SamplerAddressMode::eClampToEdge,
        }));
        inputs_pass = CreatePass(FSR2_INPUTS_COMP, 2, 3, sizeof(InputsConstants), "fsr2 inputs");
        compose_pass = CreatePass(FSR2_COMPOSE_COMP, 3, 1, sizeof(u32), "fsr2 compose");
    }
    if (!color.view || color.image.image_ci.extent.width != render_size.width ||
        color.image.image_ci.extent.height != render_size.height) {
        scheduler.Finish(); // they may still be in use
        CreateTarget(color, render_size, vk::Format::eR16G16B16A16Sfloat, "FSR 2 color");
        CreateTarget(depth, render_size, vk::Format::eR32Sfloat, "FSR 2 depth");
        CreateTarget(motion, render_size, vk::Format::eR16G16Sfloat, "FSR 2 motion");
        cmdbuf = scheduler.CommandBuffer();
    }

    const auto& [view, camera] = *current_view;
    // Without a previous frame, or past a cut, nothing in the history is of use.
    bool reset = !previous_view.has_value();
    auto reprojection = Camera::ReprojectionMatrix(
        view.world_to_clip, reset ? view.world_to_clip : previous_view->view.world_to_clip);
    if (!reprojection) {
        missing = State::NoCamera;
        return;
    }
    if (!reset) {
        const auto& a = camera.forward;
        const auto& b = previous_view->camera.forward;
        // No turn of the camera is this large in a frame: a cut.
        reset = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] < 0.5;
    }

    const InputsConstants constants = {
        .current_to_previous = *reprojection,
        .jitter = jitter,
        .depth_far = static_cast<float>(camera.depth_far),
        .depth_slope = static_cast<float>(camera.depth_slope),
        .depth_scale = view.depth.scale,
        .depth_offset = view.depth.offset,
        .near_plane = static_cast<float>(camera.near_plane),
        .srgb_encoded = srgb_encoded,
    };

    Barrier(cmdbuf,
            std::array{ToGeneral(color.image), ToGeneral(depth.image), ToGeneral(motion.image)});
    const std::array images{
        vk::DescriptorImageInfo{*sampler, color_view, vk::ImageLayout::eShaderReadOnlyOptimal},
        vk::DescriptorImageInfo{*sampler, depth_view, depth_layout},
        vk::DescriptorImageInfo{{}, *color.view, vk::ImageLayout::eGeneral},
        vk::DescriptorImageInfo{{}, *depth.view, vk::ImageLayout::eGeneral},
        vk::DescriptorImageInfo{{}, *motion.view, vk::ImageLayout::eGeneral},
    };
    std::array<vk::WriteDescriptorSet, images.size()> writes;
    for (u32 i = 0; i < images.size(); ++i) {
        writes[i] = {
            .dstBinding = i,
            .descriptorCount = 1,
            .descriptorType = i < 2 ? vk::DescriptorType::eCombinedImageSampler
                                    : vk::DescriptorType::eStorageImage,
            .pImageInfo = &images[i],
        };
    }
    cmdbuf.bindPipeline(vk::PipelineBindPoint::eCompute, *inputs_pass.pipeline);
    cmdbuf.pushDescriptorSetKHR(vk::PipelineBindPoint::eCompute, *inputs_pass.layout, 0, writes);
    cmdbuf.pushConstants(*inputs_pass.layout, vk::ShaderStageFlagBits::eCompute, 0,
                         sizeof(constants), &constants);
    cmdbuf.dispatch(Groups(render_size.width), Groups(render_size.height), 1);
    Barrier(cmdbuf, std::array{ToRead(color.image), ToRead(depth.image), ToRead(motion.image)});

    captured = Captured{frame_image, camera, reset};
}

std::optional<vk::ImageView> Fsr2Pass::Render(vk::CommandBuffer cmdbuf, const FrameInfo& frame) {
    if (!settings.enable) {
        if (context) {
            DestroyContext();
        }
        render_size = vk::Extent2D{};
        previous_view.reset();
        NextFrame(State::Off, 0);
        return std::nullopt;
    }
    if (state == State::Unsupported) {
        return std::nullopt;
    }

    const bool same_frame_kind = render_size == frame.size && view_format == frame.format &&
                                 srgb_encoded == frame.srgb_encoded;
    if (!IsShownImage(frame.image)) {
        shown_images[num_shown++ % shown_images.size()] = frame.image;
    }
    render_size = frame.size;
    view_format = frame.format;
    srgb_encoded = frame.srgb_encoded;

    State result;
    if (frame.hdr) {
        result = State::Hdr;
        render_size = vk::Extent2D{}; // no draw is moved
    } else if (frame.output_size.width < frame.size.width ||
               frame.output_size.height < frame.size.height) {
        result = State::Smaller;
        render_size = vk::Extent2D{};
    } else if (!same_frame_kind) {
        result = State::SizeMismatch;
    } else if (!captured || captured->image != frame.image) {
        result = captured ? State::NoInterface : missing;
    } else {
        result = Dispatch(cmdbuf, frame);
    }
    if (result == State::Active) {
        previous_view = current_view;
    } else {
        previous_view.reset();
    }
    NextFrame(result, frame.output_size.width);
    if (result != State::Active) {
        return std::nullopt;
    }
    return *composed.view;
}

void Fsr2Pass::NextFrame(State result, u32 output_width) {
    if (const State before = state.exchange(result); before != result) {
        LOG_INFO(Render_Vulkan, "FSR 2: {}", Status());
    }
    captured.reset();
    current_view.reset();
    missing = State::NoInterface;
    vote.Clear();
    // Frames are only moved while FSR 2 puts them back.
    jitter = {};
    if (result == State::Active) {
        const s32 phases = ffxFsr2GetJitterPhaseCount(static_cast<s32>(render_size.width),
                                                      static_cast<s32>(output_width));
        jitter_index = (jitter_index + 1) % phases;
        ffxFsr2GetJitterOffset(&jitter[0], &jitter[1], jitter_index, phases);
    }
}

Fsr2Pass::State Fsr2Pass::Dispatch(vk::CommandBuffer cmdbuf, const FrameInfo& frame) {
    bool reset = captured->reset;
    if (!context || context_input != frame.size || context_output != frame.output_size) {
        // The commands of the frame being recorded use none of what is destroyed here, but those
        // of earlier frames may.
        scheduler.Wait(*std::ranges::max_element(dispatch_ticks));
        DestroyContext();
        if (!CreateContext(frame.size, frame.output_size)) {
            return State::Unsupported;
        }
        reset = true;
    }
    scheduler.Wait(dispatch_ticks[num_dispatches % dispatch_ticks.size()]);
    dispatch_ticks[num_dispatches++ % dispatch_ticks.size()] = scheduler.CurrentTick();

    const auto now = std::chrono::steady_clock::now();
    const float elapsed_ms = std::chrono::duration<float, std::milli>(now - last_frame).count();
    last_frame = now;

    Barrier(cmdbuf, std::array{ToGeneral(upscaled.image), ToGeneral(composed.image)});

    const auto resource = [&](const Target& target, vk::Extent2D size, const wchar_t* name,
                              FfxResourceStates resource_state = FFX_RESOURCE_STATE_COMPUTE_READ) {
        return ffxGetTextureResourceVK(
            context.get(), static_cast<vk::Image>(target.image), *target.view, size.width,
            size.height, static_cast<VkFormat>(target.image.image_ci.format), name, resource_state);
    };
    FfxFsr2DispatchDescription dispatch{};
    dispatch.commandList = ffxGetCommandListVK(cmdbuf);
    dispatch.color = resource(color, frame.size, L"FSR2_InputColor");
    dispatch.depth = resource(depth, frame.size, L"FSR2_InputDepth");
    dispatch.motionVectors = resource(motion, frame.size, L"FSR2_InputMotionVectors");
    dispatch.output = resource(upscaled, frame.output_size, L"FSR2_OutputUpscaledColor",
                               FFX_RESOURCE_STATE_UNORDERED_ACCESS);
    dispatch.jitterOffset = {jitter[0], jitter[1]};
    dispatch.motionVectorScale = {1.0f, 1.0f};
    dispatch.renderSize = {frame.size.width, frame.size.height};
    dispatch.enableSharpening = frame.sharpen;
    // AMD's own conversion between the two scales is attenuation = 2 - 2 * sharpness.
    dispatch.sharpness = std::clamp(1.0f - frame.rcas_attenuation / 2.0f, 0.0f, 1.0f);
    dispatch.frameTimeDelta = std::clamp(elapsed_ms, 1.0f, 100.0f);
    dispatch.preExposure = 1.0f;
    dispatch.reset = reset;
    dispatch.cameraNear = static_cast<float>(captured->camera.near_plane);
    dispatch.cameraFar = FLT_MAX;
    dispatch.cameraFovAngleVertical = static_cast<float>(captured->camera.fov_y);
    dispatch.viewSpaceToMetersFactor = 1.0f;
    if (const FfxErrorCode error = ffxFsr2ContextDispatch(context.get(), &dispatch);
        error != FFX_OK) {
        LOG_ERROR(Render_Vulkan, "FSR 2 dispatch failed: {:#x}", static_cast<u32>(error));
        return State::Unsupported;
    }
    Compose(cmdbuf, frame);
    return State::Active;
}

void Fsr2Pass::Compose(vk::CommandBuffer cmdbuf, const FrameInfo& frame) {
    // AMD's backend leaves its output in the layout it was given.
    Barrier(cmdbuf, std::array{ToRead(upscaled.image)});
    const std::array images{
        vk::DescriptorImageInfo{*sampler, frame.view, vk::ImageLayout::eShaderReadOnlyOptimal},
        vk::DescriptorImageInfo{*sampler, *color.view, vk::ImageLayout::eShaderReadOnlyOptimal},
        vk::DescriptorImageInfo{*sampler, *upscaled.view, vk::ImageLayout::eShaderReadOnlyOptimal},
        vk::DescriptorImageInfo{{}, *composed.view, vk::ImageLayout::eGeneral},
    };
    std::array<vk::WriteDescriptorSet, images.size()> writes;
    for (u32 i = 0; i < images.size(); ++i) {
        writes[i] = {
            .dstBinding = i,
            .descriptorCount = 1,
            .descriptorType = i < 3 ? vk::DescriptorType::eCombinedImageSampler
                                    : vk::DescriptorType::eStorageImage,
            .pImageInfo = &images[i],
        };
    }
    const u32 encoded = frame.srgb_encoded;
    cmdbuf.bindPipeline(vk::PipelineBindPoint::eCompute, *compose_pass.pipeline);
    cmdbuf.pushDescriptorSetKHR(vk::PipelineBindPoint::eCompute, *compose_pass.layout, 0, writes);
    cmdbuf.pushConstants(*compose_pass.layout, vk::ShaderStageFlagBits::eCompute, 0,
                         sizeof(encoded), &encoded);
    cmdbuf.dispatch(Groups(frame.output_size.width), Groups(frame.output_size.height), 1);
    Barrier(cmdbuf, std::array{ToRead(composed.image)});
}

bool Fsr2Pass::CreateContext(vk::Extent2D input_size, vk::Extent2D output_size) {
    const VkPhysicalDevice physical_device = instance.GetPhysicalDevice();
    const size_t scratch_size = ffxFsr2GetScratchMemorySizeVK(physical_device);
    scratch = std::make_unique<u8[]>(scratch_size);

    FfxFsr2ContextDescription description{};
    if (ffxFsr2GetInterfaceVK(&description.callbacks, scratch.get(), scratch_size, physical_device,
                              nullptr) != FFX_OK) {
        LOG_ERROR(Render_Vulkan, "FSR 2 is not available on this device");
        return false;
    }
    // fsr2_inputs.comp always writes this kind of depth, whatever the game's is.
    description.flags = FFX_FSR2_ENABLE_DEPTH_INVERTED | FFX_FSR2_ENABLE_DEPTH_INFINITE |
                        FFX_FSR2_ENABLE_AUTO_EXPOSURE;
    description.maxRenderSize = {input_size.width, input_size.height};
    description.displaySize = {output_size.width, output_size.height};
    description.device = ffxGetDeviceVK(static_cast<VkDevice>(instance.GetDevice()));

    auto created = std::make_unique<FfxFsr2Context>();
    if (const FfxErrorCode error = ffxFsr2ContextCreate(created.get(), &description);
        error != FFX_OK) {
        LOG_ERROR(Render_Vulkan, "FSR 2 context not created: {:#x}", static_cast<u32>(error));
        return false;
    }
    context = std::move(created);
    context_input = input_size;
    context_output = output_size;
    CreateTarget(upscaled, output_size, vk::Format::eR16G16B16A16Sfloat, "FSR 2 output");
    CreateTarget(composed, output_size, vk::Format::eR16G16B16A16Sfloat, "FSR 2 composed");
    LOG_INFO(Render_Vulkan, "FSR 2: {}x{} to {}x{}", input_size.width, input_size.height,
             output_size.width, output_size.height);
    return true;
}

void Fsr2Pass::DestroyContext() {
    if (context) {
        scheduler.Wait(*std::ranges::max_element(dispatch_ticks));
        ffxFsr2ContextDestroy(context.get());
        context.reset();
    }
}

void Fsr2Pass::CreateTarget(Target& target, vk::Extent2D size, vk::Format format,
                            const char* name) {
    const vk::Device device = instance.GetDevice();
    target.view.reset();
    if (target.image) {
        target.image.Destroy();
    }
    target.image = VideoCore::UniqueImage(device, instance.GetAllocator());
    target.image.Create({
        .imageType = vk::ImageType::e2D,
        .format = format,
        .extent{size.width, size.height, 1},
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = vk::SampleCountFlagBits::e1,
        .usage = vk::ImageUsageFlagBits::eSampled | vk::ImageUsageFlagBits::eStorage,
        .initialLayout = vk::ImageLayout::eUndefined,
    });
    SetObjectName(device, static_cast<vk::Image>(target.image), "{}", name);
    target.view = Check<"create fsr2 image view">(device.createImageViewUnique({
        .image = target.image,
        .viewType = vk::ImageViewType::e2D,
        .format = format,
        .subresourceRange = ColorRange,
    }));
}

Fsr2Pass::Pass Fsr2Pass::CreatePass(std::span<const u32> code, u32 num_textures, u32 num_images,
                                    u32 push_constant_size, const char* name) {
    const vk::Device device = instance.GetDevice();
    std::vector<vk::DescriptorSetLayoutBinding> bindings;
    for (u32 i = 0; i < num_textures + num_images; ++i) {
        bindings.push_back({
            .binding = i,
            .descriptorType = i < num_textures ? vk::DescriptorType::eCombinedImageSampler
                                               : vk::DescriptorType::eStorageImage,
            .descriptorCount = 1,
            .stageFlags = vk::ShaderStageFlagBits::eCompute,
        });
    }
    Pass pass;
    pass.set_layout =
        Check<"create fsr2 descriptor set layout">(device.createDescriptorSetLayoutUnique({
            .flags = vk::DescriptorSetLayoutCreateFlagBits::ePushDescriptor,
            .bindingCount = static_cast<u32>(bindings.size()),
            .pBindings = bindings.data(),
        }));
    const vk::PushConstantRange push_constants = {
        .stageFlags = vk::ShaderStageFlagBits::eCompute,
        .offset = 0,
        .size = push_constant_size,
    };
    pass.layout = Check<"create fsr2 pipeline layout">(device.createPipelineLayoutUnique({
        .setLayoutCount = 1,
        .pSetLayouts = &*pass.set_layout,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &push_constants,
    }));
    const vk::ShaderModule module = CompileSPV(code, device);
    ASSERT(module);
    pass.pipeline = Check<"create fsr2 pipeline">(
        device.createComputePipelineUnique({}, {
                                                   .stage{
                                                       .stage = vk::ShaderStageFlagBits::eCompute,
                                                       .module = module,
                                                       .pName = "main",
                                                   },
                                                   .layout = *pass.layout,
                                               }));
    SetObjectName(device, *pass.pipeline, "{}", name);
    device.destroyShaderModule(module);
    return pass;
}

} // namespace Vulkan::HostPasses
