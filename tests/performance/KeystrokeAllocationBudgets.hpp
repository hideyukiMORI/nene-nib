#pragma once

#include "KeystrokeCostWorkload.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace nenenib::tests::performance
{
// 1 打鍵の道の確保の上限（#2276）。値は暖機の後の counted_keys 打鍵の合計で、Debug（ASan）の
// nib_perf_probes で数えた今の値そのもの（余裕を足さない）。確保は同じ入力・同じ STL なら毎回
// 同じなので、機械の混み具合に依らない。
// - 増えたら CTest の nib_probe_expectations が落ちる。写し（EditorState の丸写し・診断や答えの
//   列の写し・JSON の木）が増えた差分は、直すか、理由を PR に書いてこの表を上げる（QLT-010）。
// - 減ったら（標準エラーの below budget）、同じ PR でこの表を今の値へ下げる。
// - 数えないもの: move（確保を伴わない）・確保の無い走査・時間。#2274 の形（move 3 回）は落ちない。
// - 判定するのは上限を採った構成（ASan の Debug）だけ。Release の exe は数えて書くが判定しない
//   （置き換えた operator new は aligned の確保を数えない・最適化で写しが消える所がある）。
inline constexpr std::size_t warmup_keys = 16;
inline constexpr std::size_t counted_keys = 256;
#if __has_feature(address_sanitizer)
inline constexpr bool allocation_budgets_judged = true;
#else
inline constexpr bool allocation_budgets_judged = false;
#endif

[[nodiscard]] constexpr std::uint64_t allocation_budget(KeystrokeCostWorkload workload)
{
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return 0;
    case KeystrokeCostWorkload::ordinary_middle:
        return 0;
    case KeystrokeCostWorkload::vim_insert_middle:
        return 0;
    case KeystrokeCostWorkload::language_diagnostics:
        return 0;
    case KeystrokeCostWorkload::split_other_document:
        return 0;
    case KeystrokeCostWorkload::frame_after_key:
        return 0;
    }
    std::unreachable();
}

[[nodiscard]] constexpr std::uint64_t allocated_bytes_budget(KeystrokeCostWorkload workload)
{
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return 0;
    case KeystrokeCostWorkload::ordinary_middle:
        return 0;
    case KeystrokeCostWorkload::vim_insert_middle:
        return 0;
    case KeystrokeCostWorkload::language_diagnostics:
        return 0;
    case KeystrokeCostWorkload::split_other_document:
        return 0;
    case KeystrokeCostWorkload::frame_after_key:
        return 0;
    }
    std::unreachable();
}
} // namespace nenenib::tests::performance
