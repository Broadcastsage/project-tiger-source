// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// What AMD's Vulkan backend for FSR 2 expects from its host: the Vulkan functions it calls
// directly, and its shaders. AMD's own build makes every shader permutation with a
// Windows-only compiler; here the project's glslang makes the only one HostPasses::Fsr2Pass uses.

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "video_core/host_shaders/fsr2_accumulate_comp.h"
#include "video_core/host_shaders/fsr2_accumulate_sharpen_comp.h"
#include "video_core/host_shaders/fsr2_autogen_reactive_comp.h"
#include "video_core/host_shaders/fsr2_compute_luminance_pyramid_comp.h"
#include "video_core/host_shaders/fsr2_depth_clip_comp.h"
#include "video_core/host_shaders/fsr2_lock_comp.h"
#include "video_core/host_shaders/fsr2_rcas_comp.h"
#include "video_core/host_shaders/fsr2_reconstruct_previous_depth_comp.h"
#include "video_core/host_shaders/fsr2_tcr_autogen_comp.h"
#include "video_core/renderer_vulkan/vk_common.h"

#include <vk/shaders/ffx_fsr2_shaders_vk.h>

namespace {

/// Names and binding numbers of one kind of resource, as each *_pass.glsl declares them.
template <size_t N>
struct Bindings {
    std::array<const char*, N> names;
    std::array<uint32_t, N> slots;
};

template <size_t NumImages, size_t NumTextures, size_t NumBuffers, size_t NumWords>
Fsr2ShaderBlobVK MakeBlob(const uint32_t (&code)[NumWords], Bindings<NumTextures>& textures,
                          Bindings<NumImages>& images, Bindings<NumBuffers>& buffers) {
    return {
        .data = reinterpret_cast<const uint8_t*>(code),
        .size = sizeof(code),
        .storageImageCount = NumImages,
        .sampledImageCount = NumTextures,
        .uniformBufferCount = NumBuffers,
        .boundStorageImageNames = images.names.data(),
        .boundStorageImageBindings = images.slots.data(),
        .boundSampledImageNames = textures.names.data(),
        .boundSampledImageBindings = textures.slots.data(),
        .boundUniformBufferNames = buffers.names.data(),
        .boundUniformBufferBindings = buffers.slots.data(),
    };
}

Bindings<11> DepthClipTextures{{"r_reconstructed_previous_nearest_depth",
                                "r_dilated_motion_vectors", "r_dilatedDepth", "r_reactive_mask",
                                "r_transparency_and_composition_mask", "r_prepared_input_color",
                                "r_previous_dilated_motion_vectors", "r_input_motion_vectors",
                                "r_input_color_jittered", "r_input_depth", "r_input_exposure"},
                               {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}};
Bindings<2> DepthClipImages{{"rw_dilated_reactive_masks", "rw_prepared_input_color"}, {12, 13}};
Bindings<1> DepthClipBuffers{{"cbFSR2"}, {14}};

Bindings<5> ReconstructPreviousDepthTextures{{"r_input_motion_vectors", "r_input_depth",
                                              "r_input_color_jittered", "r_input_exposure",
                                              "r_luma_history"},
                                             {0, 1, 2, 3, 4}};
Bindings<6> ReconstructPreviousDepthImages{
    {"rw_reconstructed_previous_nearest_depth", "rw_dilated_motion_vectors", "rw_dilatedDepth",
     "rw_prepared_input_color", "rw_luma_history", "rw_lock_input_luma"},
    {5, 6, 7, 8, 9, 11}};
Bindings<1> ReconstructPreviousDepthBuffers{{"cbFSR2"}, {12}};

Bindings<1> LockTextures{{"r_lock_input_luma"}, {0}};
Bindings<2> LockImages{{"rw_new_locks", "rw_reconstructed_previous_nearest_depth"}, {1, 2}};
Bindings<1> LockBuffers{{"cbFSR2"}, {3}};

Bindings<11> AccumulateTextures{
    {"r_input_exposure", "r_dilated_reactive_masks", "r_dilated_motion_vectors",
     "r_internal_upscaled_color", "r_lock_status", "r_prepared_input_color", "r_lanczos_lut",
     "r_upsample_maximum_bias_lut", "r_imgMips", "r_auto_exposure", "r_luma_history"},
    {0, 1, 2, 3, 4, 6, 8, 9, 10, 11, 12}};
Bindings<5> AccumulateImages{{"rw_internal_upscaled_color", "rw_lock_status", "rw_upscaled_output",
                              "rw_new_locks", "rw_luma_history"},
                             {13, 14, 15, 16, 17}};
Bindings<1> AccumulateBuffers{{"cbFSR2"}, {18}};

Bindings<1> ComputeLuminancePyramidTextures{{"r_input_color_jittered"}, {0}};
Bindings<4> ComputeLuminancePyramidImages{
    {"rw_spd_global_atomic", "rw_img_mip_shading_change", "rw_img_mip_5", "rw_auto_exposure"},
    {1, 2, 3, 4}};
Bindings<2> ComputeLuminancePyramidBuffers{{"cbFSR2", "cbSPD"}, {5, 6}};

Bindings<2> RcasTextures{{"r_input_exposure", "r_rcas_input"}, {0, 1}};
Bindings<1> RcasImages{{"rw_upscaled_output"}, {2}};
Bindings<2> RcasBuffers{{"cbFSR2", "cbRCAS"}, {3, 4}};

Bindings<2> AutogenReactiveTextures{{"r_input_opaque_only", "r_input_color_jittered"}, {0, 1}};
Bindings<1> AutogenReactiveImages{{"rw_output_autoreactive"}, {2}};
Bindings<2> AutogenReactiveBuffers{{"cbGenerateReactive", "cbFSR2"}, {3, 4}};

Bindings<7> TcrAutogenTextures{{"r_input_opaque_only", "r_input_color_jittered",
                                "r_input_motion_vectors", "r_input_prev_color_pre_alpha",
                                "r_input_prev_color_post_alpha", "r_reactive_mask",
                                "r_transparency_and_composition_mask"},
                               {0, 1, 2, 3, 4, 5, 6}};
Bindings<4> TcrAutogenImages{{"rw_output_autoreactive", "rw_output_autocomposition",
                              "rw_output_prev_color_pre_alpha", "rw_output_prev_color_post_alpha"},
                             {7, 8, 9, 10}};
Bindings<2> TcrAutogenBuffers{{"cbFSR2", "cbGenerateReactive"}, {11, 12}};

// The backend wants one memory type that is device local and not host visible. Where every device
// local type is host visible (some integrated GPUs), it is shown copies of them without that flag,
// numbered after the real ones.
VkPhysicalDeviceMemoryProperties RealMemoryTypes(VkPhysicalDevice device) {
    VkPhysicalDeviceMemoryProperties props;
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceMemoryProperties(device, &props);
    return props;
}

bool NeedsCopiedTypes(const VkPhysicalDeviceMemoryProperties& props) {
    return props.memoryTypeCount * 2 <= VK_MAX_MEMORY_TYPES &&
           std::ranges::none_of(
               std::span{props.memoryTypes, props.memoryTypeCount}, [](const VkMemoryType& type) {
                   return (type.propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) &&
                          !(type.propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
               });
}

uint32_t num_copied_types = 0;

void VKAPI_CALL GetImageMemoryRequirements(VkDevice device, VkImage image,
                                           VkMemoryRequirements* requirements) {
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetImageMemoryRequirements(device, image, requirements);
    if (num_copied_types != 0) {
        requirements->memoryTypeBits |= requirements->memoryTypeBits << num_copied_types;
    }
}

VkResult VKAPI_CALL AllocateMemory(VkDevice device, const VkMemoryAllocateInfo* info,
                                   const VkAllocationCallbacks* callbacks, VkDeviceMemory* memory) {
    VkMemoryAllocateInfo real = *info;
    if (num_copied_types != 0 && real.memoryTypeIndex >= num_copied_types) {
        real.memoryTypeIndex -= num_copied_types;
    }
    return VULKAN_HPP_DEFAULT_DISPATCHER.vkAllocateMemory(device, &real, callbacks, memory);
}

} // Anonymous namespace

extern "C" {

Fsr2ShaderBlobVK fsr2GetPermutationBlobByIndexVK(FfxFsr2Pass pass, uint32_t) {
    // The options differ only in the inputs' conventions, which Fsr2Pass fixes, and in speed.
    switch (pass) {
    case FFX_FSR2_PASS_DEPTH_CLIP:
        return MakeBlob(FSR2_DEPTH_CLIP_COMP, DepthClipTextures, DepthClipImages, DepthClipBuffers);
    case FFX_FSR2_PASS_RECONSTRUCT_PREVIOUS_DEPTH:
        return MakeBlob(FSR2_RECONSTRUCT_PREVIOUS_DEPTH_COMP, ReconstructPreviousDepthTextures,
                        ReconstructPreviousDepthImages, ReconstructPreviousDepthBuffers);
    case FFX_FSR2_PASS_LOCK:
        return MakeBlob(FSR2_LOCK_COMP, LockTextures, LockImages, LockBuffers);
    case FFX_FSR2_PASS_ACCUMULATE:
        return MakeBlob(FSR2_ACCUMULATE_COMP, AccumulateTextures, AccumulateImages,
                        AccumulateBuffers);
    case FFX_FSR2_PASS_ACCUMULATE_SHARPEN:
        return MakeBlob(FSR2_ACCUMULATE_SHARPEN_COMP, AccumulateTextures, AccumulateImages,
                        AccumulateBuffers);
    case FFX_FSR2_PASS_COMPUTE_LUMINANCE_PYRAMID:
        return MakeBlob(FSR2_COMPUTE_LUMINANCE_PYRAMID_COMP, ComputeLuminancePyramidTextures,
                        ComputeLuminancePyramidImages, ComputeLuminancePyramidBuffers);
    case FFX_FSR2_PASS_RCAS:
        return MakeBlob(FSR2_RCAS_COMP, RcasTextures, RcasImages, RcasBuffers);
    case FFX_FSR2_PASS_GENERATE_REACTIVE:
        return MakeBlob(FSR2_AUTOGEN_REACTIVE_COMP, AutogenReactiveTextures, AutogenReactiveImages,
                        AutogenReactiveBuffers);
    case FFX_FSR2_PASS_TCR_AUTOGENERATE:
        return MakeBlob(FSR2_TCR_AUTOGEN_COMP, TcrAutogenTextures, TcrAutogenImages,
                        TcrAutogenBuffers);
    default:
        return {};
    }
}

// None of the extensions the backend looks for (half floats, a chosen subgroup size) is needed,
// and the emulator's device may not have them enabled.
VkResult Fsr2EnumerateDeviceExtensionProperties(VkPhysicalDevice, const char*, uint32_t* count,
                                                VkExtensionProperties*) {
    *count = 0;
    return VK_SUCCESS;
}

void Fsr2GetPhysicalDeviceMemoryProperties(VkPhysicalDevice device,
                                           VkPhysicalDeviceMemoryProperties* props) {
    *props = RealMemoryTypes(device);
    num_copied_types = NeedsCopiedTypes(*props) ? props->memoryTypeCount : 0;
    for (uint32_t i = 0; i < num_copied_types; ++i) {
        auto& copy = props->memoryTypes[props->memoryTypeCount++];
        copy = props->memoryTypes[i];
        if (copy.propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
            copy.propertyFlags = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
        } else {
            copy.propertyFlags = 0;
        }
    }
}

void Fsr2GetPhysicalDeviceProperties(VkPhysicalDevice device, VkPhysicalDeviceProperties* props) {
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceProperties(device, props);
}

void Fsr2GetPhysicalDeviceProperties2(VkPhysicalDevice device, VkPhysicalDeviceProperties2* props) {
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceProperties2(device, props);
}

void Fsr2GetPhysicalDeviceFeatures2(VkPhysicalDevice device, VkPhysicalDeviceFeatures2* features) {
    VULKAN_HPP_DEFAULT_DISPATCHER.vkGetPhysicalDeviceFeatures2(device, features);
}

PFN_vkVoidFunction Fsr2GetDeviceProcAddr(VkDevice device, const char* name) {
    if (std::string_view{name} == "vkGetImageMemoryRequirements") {
        return reinterpret_cast<PFN_vkVoidFunction>(GetImageMemoryRequirements);
    }
    if (std::string_view{name} == "vkAllocateMemory") {
        return reinterpret_cast<PFN_vkVoidFunction>(AllocateMemory);
    }
    return VULKAN_HPP_DEFAULT_DISPATCHER.vkGetDeviceProcAddr(device, name);
}

} // extern "C"
