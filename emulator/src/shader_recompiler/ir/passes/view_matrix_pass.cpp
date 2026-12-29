// SPDX-FileCopyrightText: Copyright 2026 Project Tiger contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include <algorithm>
#include <array>
#include <optional>

#include "shader_recompiler/ir/program.h"

namespace Shader::Optimization {

namespace {

struct ConstantRead {
    u32 buffer;
    u32 dword_offset;
};

std::optional<ConstantRead> AsConstantRead(IR::Value value) {

    if (value.IsImmediate()) {
        return std::nullopt;
    }
    const IR::Inst* inst = value.Inst();
    if (inst->GetOpcode() == IR::Opcode::BitCastF32U32) {
        return AsConstantRead(inst->Arg(0));
    }
    if (inst->GetOpcode() != IR::Opcode::ReadConstBuffer || !inst->Arg(0).IsImmediate() ||
        !inst->Arg(1).IsImmediate()) {
        return std::nullopt;
    }
    return ConstantRead{inst->Arg(0).U32(), inst->Arg(1).U32()};
}

/// The four constants of m0 * x + m1 * y + m2 * z + m3, in any order.
class LinearForm {
public:
    bool Match(IR::Value value) {
        return AddTerm(value, 0) && num_factors == 3 && num_offsets == 1;
    }

    /// The constants' buffer and lowest offset, when they are one row of a 4x4 matrix whose
    /// columns are consecutive (offsets n, n + 4, n + 8 and, for the translation, n + 12).
    std::optional<ConstantRead> MatrixRow() const {
        auto rows = factors;
        std::ranges::sort(rows, {}, &ConstantRead::dword_offset);
        const ConstantRead first = rows[0];
        for (u32 i = 0; i < 3; ++i) {
            if (rows[i].buffer != first.buffer ||
                rows[i].dword_offset != first.dword_offset + i * 4) {
                return std::nullopt;
            }
        }
        if (offset.buffer != first.buffer || offset.dword_offset != first.dword_offset + 12) {
            return std::nullopt;
        }
        return first;
    }

private:
    static constexpr u32 MaxDepth = 8;

    bool AddFactor(const IR::Value& lhs, const IR::Value& rhs) {
        const auto left = AsConstantRead(lhs);
        const auto right = AsConstantRead(rhs);
        if (left.has_value() == right.has_value() || num_factors == factors.size()) {
            return false;
        }
        factors[num_factors++] = left ? *left : *right;
        return true;
    }

    bool AddTerm(IR::Value value, u32 depth) {

        if (value.IsImmediate() || depth > MaxDepth) {
            return false;
        }
        if (const auto constant = AsConstantRead(value)) {
            offset = *constant;
            return ++num_offsets == 1;
        }
        const IR::Inst* inst = value.Inst();
        switch (inst->GetOpcode()) {
        case IR::Opcode::FPAdd32:
            return AddTerm(inst->Arg(0), depth + 1) && AddTerm(inst->Arg(1), depth + 1);
        case IR::Opcode::FPMul32:
            return AddFactor(inst->Arg(0), inst->Arg(1));
        case IR::Opcode::FPFma32:
            return AddFactor(inst->Arg(0), inst->Arg(1)) && AddTerm(inst->Arg(2), depth + 1);
        case IR::Opcode::SelectF32: {
            // A culled vertex is moved out of view by a constant position.
            const bool first_constant = inst->Arg(1).IsImmediate();
            const bool second_constant = inst->Arg(2).IsImmediate();
            if (first_constant == second_constant) {
                return false;
            }
            return AddTerm(inst->Arg(first_constant ? 2 : 1), depth + 1);
        }
        default:
            return false;
        }
    }

    std::array<ConstantRead, 3> factors{};
    ConstantRead offset{};
    u32 num_factors{};
    u32 num_offsets{};
};

} // Anonymous namespace

void FindViewMatrixPass(IR::Program& program) {
    Info& info = program.info;
    info.view_matrix = {.scanned = true};
    if (info.sw_stage != SwStage::Vertex) {
        return;
    }

    std::array<std::optional<ConstantRead>, 4> rows{};
    std::array<u32, 4> num_stores{};
    for (const IR::Block* block : program.blocks) {
        for (const IR::Inst& inst : block->Instructions()) {
            if (inst.GetOpcode() != IR::Opcode::SetAttribute ||
                inst.Arg(0).Attribute() != IR::Attribute::Position0) {
                continue;
            }
            const u32 component = inst.Arg(2).U32();
            ++num_stores[component];
            LinearForm form;
            if (form.Match(inst.Arg(1))) {
                rows[component] = form.MatrixRow();
            }
        }
    }

    for (u32 i = 0; i < 4; ++i) {
        if (num_stores[i] != 1 || !rows[i] || rows[i]->buffer != rows[0]->buffer ||
            rows[i]->dword_offset != rows[0]->dword_offset + i) {
            return;
        }
    }
    info.view_matrix = {
        .buffer = static_cast<s16>(rows[0]->buffer),
        .dword_offset = static_cast<u16>(rows[0]->dword_offset),
        .scanned = true,
    };
}

} // namespace Shader::Optimization
