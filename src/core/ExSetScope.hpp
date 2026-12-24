#pragma once

#include <cstdint>

namespace nenenib::core
{
// `:set` の族が値を読み書きする層（#2463・ADR 0196 の 2026-12-24 の追補）。文書ごとの層を持つのは
// 'tabstop' 'shiftwidth' 'softtabstop' 'expandtab' の 4 つだけで、ほかの option はどの層でも同じ
// 1 つの値を読み書きする（#1561）。
enum class ExSetScope : std::uint8_t
{
    // `:set`。設定の既定を変え、今の文書の上書きを外す。読むのは文書に効く値。
    both,
    // `:setlocal`。今の文書の上書きだけを置く（保存しない）。読むのは文書に効く値。
    document,
    // `:setglobal`。設定の既定だけを変え、読む。
    standard,
};
} // namespace nenenib::core
