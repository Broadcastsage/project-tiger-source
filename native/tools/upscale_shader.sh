#!/bin/sh
# upscale_shader.sh : makes src/upscale_motion.h from src/upscale_motion.comp (glslang and spirv-val of the Vulkan SDK or the system's packages). Only after a change.
cd "$(dirname "$0")/../src" || exit 1
glslang -V --target-env vulkan1.3 -o upscale_motion.spv upscale_motion.comp > /dev/null || { glslang -V --target-env vulkan1.3 upscale_motion.comp; exit 1; }
spirv-val --target-env vulkan1.3 upscale_motion.spv || exit 1
{
    echo '// SPDX-License-Identifier: GPL-2.0-or-later'
    echo '// upscale_motion.comp as SPIR-V: made by tools/upscale_shader.sh, not by hand'
    echo '#pragma once'
    echo '#include <stdint.h>'
    echo 'static const uint32_t upscale_motion_spv[] = {'
    od -An -v -tx4 -w32 upscale_motion.spv | sed 's/ \([0-9a-f]*\)/0x\1,/g'
    echo '};'
} > upscale_motion.h
rm upscale_motion.spv
