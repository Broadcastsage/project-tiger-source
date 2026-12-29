// SPDX-License-Identifier: GPL-2.0-or-later
// d1native: the display's picture of a smaller scene, recorded where the game scales it (draw.c): FSR 1, or the motion pass and a temporal upscaler.
#pragma once
#include "d1upscale.h"
#include "upscale.h"
#include "vk_int.h"

typedef struct {
    VkImage img;
    VkImageView view;
    VkFormat fmt;
    u32 w, h;
    VkImageView stencil, no_stencil;  // depth: its other half as unsigned integers, or, when there is none, anything of that kind
} D1UpTarget;
typedef struct { VkImage img; VkImageView view; } D1UpResult;  // RGBA16F, VK_IMAGE_LAYOUT_GENERAL, readable after a barrier
// Outside a render pass, after a full barrier. color: linear light when its format is sRGB, else as on the screen. w, h: the part of both in use. 0: nothing recorded
int d1_up_picture(VkCommandBuffer cb, int kind, const D1UpTarget* color, const D1UpTarget* depth, u32 w, u32 h, u32 W, u32 H, u32 cam, D1UpResult* out);
void d1_up_picture_missed(void);  // a frame went by without: what the last one left behind isn't the frame before the next one's
