// The part of the FidelityFX API (FSR SDK 2.4.0) that d1native uses, taken from AMD's headers ffx_api.h, ffx_api_types.h,
// ffx_api_vk.h and ffx_upscale.h (github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK, tag v2.4.0) and put together in one
// file for C. The values and the layouts are AMD's; the comments are ours.
//
// Copyright (C) 2026 Advanced Micro Devices, Inc.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <wchar.h>
#include <vulkan/vulkan.h>

enum {
    FFX_API_SURFACE_FORMAT_UNKNOWN = 0,
    FFX_API_SURFACE_FORMAT_R16G16B16A16_FLOAT = 4,
    FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM = 10,
    FFX_API_SURFACE_FORMAT_R8G8B8A8_SRGB = 12,
    FFX_API_SURFACE_FORMAT_R11G11B10_FLOAT = 16,
    FFX_API_SURFACE_FORMAT_R10G10B10A2_UNORM = 17,
    FFX_API_SURFACE_FORMAT_R16G16_FLOAT = 18,
    FFX_API_SURFACE_FORMAT_R8_UNORM = 25,
    FFX_API_SURFACE_FORMAT_R32_FLOAT = 28,
};
enum { FFX_API_RESOURCE_USAGE_READ_ONLY = 0, FFX_API_RESOURCE_USAGE_UAV = 2, FFX_API_RESOURCE_USAGE_DEPTHTARGET = 4, FFX_API_RESOURCE_USAGE_STENCILTARGET = 32 };
enum { FFX_API_RESOURCE_STATE_COMMON = 1, FFX_API_RESOURCE_STATE_UNORDERED_ACCESS = 2, FFX_API_RESOURCE_STATE_COMPUTE_READ = 4 };
enum { FFX_API_RESOURCE_TYPE_TEXTURE2D = 2 };

struct FfxApiDimensions2D { uint32_t width, height; };
struct FfxApiFloatCoords2D { float x, y; };
struct FfxApiResourceDescription { uint32_t type, format, width, height, depth, mipCount, flags, usage; };
struct FfxApiResource { void* resource; struct FfxApiResourceDescription description; uint32_t state; };
typedef struct FfxApiEffectMemoryUsage { uint64_t totalUsageInBytes, aliasableUsageInBytes; } FfxApiEffectMemoryUsage;

enum {
    FFX_API_RETURN_OK = 0, FFX_API_RETURN_ERROR, FFX_API_RETURN_ERROR_UNKNOWN_DESCTYPE, FFX_API_RETURN_ERROR_RUNTIME_ERROR, FFX_API_RETURN_NO_PROVIDER,
    FFX_API_RETURN_ERROR_MEMORY, FFX_API_RETURN_ERROR_PARAMETER, FFX_API_RETURN_PROVIDER_NO_SUPPORT_NEW_DESCTYPE
};
typedef void* ffxContext;
typedef uint32_t ffxReturnCode_t;
typedef struct ffxApiHeader { uint64_t type; struct ffxApiHeader* pNext; } ffxApiHeader;
typedef void (*ffxApiMessage)(uint32_t type, const wchar_t* message);

#define FFX_API_QUERY_DESC_TYPE_GET_VERSIONS 4u
struct ffxQueryDescGetVersions { ffxApiHeader header; uint64_t createDescType; void* device; uint64_t* outputCount; uint64_t* versionIds; const char** versionNames; };
#define FFX_API_DESC_TYPE_OVERRIDE_VERSION 5u
struct ffxOverrideVersion { ffxApiHeader header; uint64_t versionId; };
#define FFX_API_QUERY_DESC_TYPE_GET_PROVIDER_VERSION 6u
struct ffxQueryGetProviderVersion { ffxApiHeader header; uint64_t versionId; const char* versionName; };

typedef ffxReturnCode_t (*PfnFfxCreateContext)(ffxContext* context, ffxApiHeader* desc, const void* memCb);
typedef ffxReturnCode_t (*PfnFfxDestroyContext)(ffxContext* context, const void* memCb);
typedef ffxReturnCode_t (*PfnFfxConfigure)(ffxContext* context, const ffxApiHeader* desc);
typedef ffxReturnCode_t (*PfnFfxQuery)(ffxContext* context, ffxApiHeader* desc);
typedef ffxReturnCode_t (*PfnFfxDispatch)(ffxContext* context, const ffxApiHeader* desc);

// Vulkan
typedef struct VkDeviceContext { VkDevice vkDevice; VkPhysicalDevice vkPhysicalDevice; PFN_vkGetDeviceProcAddr vkDeviceProcAddr; } VkDeviceContext;
#define FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_VK 0x01000003u
struct ffxCreateBackendVKDesc { ffxApiHeader header; VkDeviceContext deviceContext; };

// upscaling
#define FFX_UPSCALER_VERSION ((4u << 22) | (1u << 12) | 2u)
enum {
    FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE = 1 << 0, FFX_UPSCALE_ENABLE_DISPLAY_RESOLUTION_MOTION_VECTORS = 1 << 1,
    FFX_UPSCALE_ENABLE_MOTION_VECTORS_JITTER_CANCELLATION = 1 << 2, FFX_UPSCALE_ENABLE_DEPTH_INVERTED = 1 << 3, FFX_UPSCALE_ENABLE_DEPTH_INFINITE = 1 << 4,
    FFX_UPSCALE_ENABLE_AUTO_EXPOSURE = 1 << 5, FFX_UPSCALE_ENABLE_DYNAMIC_RESOLUTION = 1 << 6, FFX_UPSCALE_ENABLE_DEBUG_CHECKING = 1 << 7,
    FFX_UPSCALE_ENABLE_NON_LINEAR_COLORSPACE = 1 << 8, FFX_UPSCALE_ENABLE_DEBUG_VISUALIZATION = 1 << 9
};
enum { FFX_UPSCALE_FLAG_DRAW_DEBUG_VIEW = 1 << 0, FFX_UPSCALE_FLAG_NON_LINEAR_COLOR_SRGB = 1 << 1 };
#define FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE 0x00010000u
struct ffxCreateContextDescUpscale {
    ffxApiHeader header;
    uint32_t flags;
    struct FfxApiDimensions2D maxRenderSize, maxUpscaleSize;
    ffxApiMessage fpMessage;
};
#define FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION 0x0001000bu
struct ffxCreateContextDescUpscaleVersion { ffxApiHeader header; uint32_t version; };
#define FFX_API_DISPATCH_DESC_TYPE_UPSCALE 0x00010001u
struct ffxDispatchDescUpscale {
    ffxApiHeader header;
    void* commandList;
    struct FfxApiResource color, depth, motionVectors, exposure, reactive, transparencyAndComposition, output;
    struct FfxApiFloatCoords2D jitterOffset;       // pixels of the small picture
    struct FfxApiFloatCoords2D motionVectorScale;  // to pixels of the small picture; from here to where the pixel was
    struct FfxApiDimensions2D renderSize, upscaleSize;
    bool enableSharpening;
    float sharpness;       // 0 to 1
    float frameTimeDelta;  // milliseconds
    float preExposure;
    bool reset;
    float cameraNear, cameraFar;
    float cameraFovAngleVertical;  // radians
    float viewSpaceToMetersFactor;
    uint32_t flags;
};
#define FFX_API_CONFIGURE_DESC_TYPE_UPSCALE_KEYVALUE 0x00010007u
struct ffxConfigureDescUpscaleKeyValue { ffxApiHeader header; uint64_t key, u64; void* ptr; };
#define FFX_API_QUERY_DESC_TYPE_UPSCALE_GPU_MEMORY_USAGE 0x00010008u
struct ffxQueryDescUpscaleGetGPUMemoryUsage { ffxApiHeader header; struct FfxApiEffectMemoryUsage* gpuMemoryUsageUpscaler; };
