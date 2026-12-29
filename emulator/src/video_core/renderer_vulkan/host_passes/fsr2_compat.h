// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Included ahead of every AMD FidelityFX FSR 2 source file. The sources are used unmodified;
// this gives them the Microsoft C runtime helpers they use on other platforms, and sends the
// Vulkan functions they call directly to the emulator, which does not link the Vulkan loader.

#pragma once

#include <codecvt>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <locale>

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#ifndef _WIN32
template <typename T, size_t N>
constexpr size_t Fsr2CountOf(const T (&)[N]) {
    return N;
}
#define _countof(array) Fsr2CountOf(array)

template <size_t N>
void wcscpy_s(wchar_t (&dst)[N], const wchar_t* src) {
    std::wcsncpy(dst, src, N - 1);
    dst[N - 1] = L'\0';
}

template <size_t N>
void strcpy_s(char (&dst)[N], const char* src) {
    std::strncpy(dst, src, N - 1);
    dst[N - 1] = '\0';
}

template <size_t N>
void wcstombs_s(size_t* converted, char (&dst)[N], const wchar_t* src, size_t max) {
    const size_t length = std::wcstombs(dst, src, max < N ? max : N - 1);
    dst[N - 1] = '\0';
    if (converted) {
        *converted = length + 1;
    }
}
#endif

// Defined by the emulator (host_passes/fsr2_backend.cpp).
extern "C" {
VkResult Fsr2EnumerateDeviceExtensionProperties(VkPhysicalDevice device, const char* layer,
                                                uint32_t* count, VkExtensionProperties* props);
void Fsr2GetPhysicalDeviceMemoryProperties(VkPhysicalDevice device,
                                           VkPhysicalDeviceMemoryProperties* props);
void Fsr2GetPhysicalDeviceProperties(VkPhysicalDevice device, VkPhysicalDeviceProperties* props);
void Fsr2GetPhysicalDeviceProperties2(VkPhysicalDevice device, VkPhysicalDeviceProperties2* props);
void Fsr2GetPhysicalDeviceFeatures2(VkPhysicalDevice device, VkPhysicalDeviceFeatures2* features);
PFN_vkVoidFunction Fsr2GetDeviceProcAddr(VkDevice device, const char* name);
}

#define vkEnumerateDeviceExtensionProperties Fsr2EnumerateDeviceExtensionProperties
#define vkGetPhysicalDeviceMemoryProperties Fsr2GetPhysicalDeviceMemoryProperties
#define vkGetPhysicalDeviceProperties Fsr2GetPhysicalDeviceProperties
#define vkGetPhysicalDeviceProperties2 Fsr2GetPhysicalDeviceProperties2
#define vkGetPhysicalDeviceFeatures2 Fsr2GetPhysicalDeviceFeatures2
#define vkGetDeviceProcAddr Fsr2GetDeviceProcAddr
