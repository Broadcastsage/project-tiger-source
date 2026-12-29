// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <array>
#include <gtest/gtest.h>

#include "common/object_pool.h"
#include "shader_recompiler/ir/ir_emitter.h"
#include "shader_recompiler/ir/passes/ir_passes.h"
#include "shader_recompiler/ir/program.h"

namespace {

using namespace Shader;

struct ViewMatrixPass : testing::Test {
    Common::ObjectPool<IR::Inst> inst_pool{256};
    IR::Block block{inst_pool};
    IR::IREmitter ir{block};
    Info info{};
    IR::Program program{info};

    IR::F32 Constant(u32 dword, u32 buffer = 1) {
        return ir.BitCast<IR::F32>(ir.ReadConstBuffer(ir.Imm32(buffer), ir.Imm32(dword), {}));
    }

    /// One component of matrix * (x, y, z, 1), summed the way the game's compiler does.
    IR::F32 Row(u32 base, u32 row, u32 step = 4, u32 buffer = 1) {
        const std::array position{ir.GetAttribute(IR::Attribute::Param0, 0),
                                  ir.GetAttribute(IR::Attribute::Param0, 1),
                                  ir.GetAttribute(IR::Attribute::Param0, 2)};
        IR::F32 sum = ir.FPAdd(ir.FPMul(Constant(base + row, buffer), position[0]),
                               Constant(base + row + step * 3, buffer));
        sum = ir.FPAdd(ir.FPMul(position[1], Constant(base + row + step, buffer)), sum);
        return ir.FPFma(Constant(base + row + step * 2, buffer), position[2], sum);
    }

    void Export(u32 component, const IR::F32& value) {
        ir.SetAttribute(IR::Attribute::Position0, value, component);
    }

    void Run(SwStage stage = SwStage::Vertex) {
        info.sw_stage = stage;
        program.blocks = {&block};
        Optimization::FindViewMatrixPass(program);
    }
};

TEST_F(ViewMatrixPass, FindsTheMatrix) {
    for (u32 row = 0; row < 4; ++row) {
        Export(row, Row(20, row));
    }
    Run();
    EXPECT_EQ(info.view_matrix.buffer, 1);
    EXPECT_EQ(info.view_matrix.dword_offset, 20);
}

TEST_F(ViewMatrixPass, SeesThroughCulledVertices) {
    const IR::U1 culled = ir.GetScc();
    for (u32 row = 0; row < 4; ++row) {
        Export(row, IR::F32{ir.Select(culled, ir.Imm32(10000.f), Row(0, row))});
    }
    Run();
    EXPECT_EQ(info.view_matrix.buffer, 1);
    EXPECT_EQ(info.view_matrix.dword_offset, 0);
}

TEST_F(ViewMatrixPass, IgnoresOtherPositions) {
    // A full-screen triangle.
    for (u32 row = 0; row < 4; ++row) {
        Export(row, row < 2 ? ir.GetAttribute(IR::Attribute::Param0, row) : ir.Imm32(1.f));
    }
    Run();
    EXPECT_EQ(info.view_matrix.buffer, -1);
}

TEST_F(ViewMatrixPass, IgnoresRowsOfDifferentMatrices) {
    for (u32 row = 0; row < 4; ++row) {
        Export(row, Row(row == 3 ? 16 : 0, row));
    }
    Run();
    EXPECT_EQ(info.view_matrix.buffer, -1);
}

TEST_F(ViewMatrixPass, IgnoresOtherLayoutsAndStages) {
    for (u32 row = 0; row < 4; ++row) {
        Export(row, Row(0, row, 5));
    }
    Run();
    EXPECT_EQ(info.view_matrix.buffer, -1);
    Run(SwStage::Fragment);
    EXPECT_EQ(info.view_matrix.buffer, -1);
}

} // namespace
