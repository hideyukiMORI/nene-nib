#pragma once

#include "KeystrokeCostWorkload.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace nenenib::tests::performance
{
// 1 打鍵の道の確保の上限（#2276）。値は暖機の後の counted_keys 打鍵の合計で、nib_perf_probes で
// 数えた今の値そのもの（余裕を足さない）。確保は同じ入力・同じ STL なら毎回同じなので、機械の混み
// 具合に依らない。Debug（ASan の確保の hook）と Release（置き換えた operator new）は 6 本とも同じ
// 値で、どちらも 3 回流して同じだった（2026-12-15）。だから 1 つの列で両方の構成を判定する（手元
// の check.ps1 の Debug と CI の Release の ctest の両方で落ちる）。打鍵の数は Debug の
// nib_probe_expectations（TIMEOUT 60 秒）を圧さないよう 64（暖機 8）にした（6 本で約 0.7 秒）。
// #2305 で打鍵の道の EditorState の丸写しを move にして、frame-after-key のほかの 5 本を実測へ
// 下げた（Debug と Release で同じ値）。#2307 で状態の設定を共有の値にして lsp-diagnostics-100 を
// 下げた（診断を置き直す状態の写しが設定を写さない）。
// - 増えたら CTest の nib_probe_expectations が落ちる。写し（EditorState の丸写し・診断や答えの
//   列の写し・JSON の木）が増えた差分は、直すか、理由を PR に書いてこの表を上げる（QLT-010）。
// - 減ったら（標準エラーの below budget）、同じ PR でこの表を今の値へ下げる。
// - 数えないもの: move（確保を伴わない）・確保の無い走査・時間。#2274 の形（打鍵ごとの EditorState
//   の move）は落ちない（#2269 の前 59406870・後 cba2f7be・#2274 の直し abd0e19c で 6 本とも同じ
//   回数と byte を実測した）。それは measure-speed.py --pair の交互の測定が見る。
// - Release は aligned の operator new を数えない（今の 6 本の道には無い: Debug と同じ値）。
inline constexpr std::size_t warmup_keys = 8;
inline constexpr std::size_t counted_keys = 64;

[[nodiscard]] constexpr std::uint64_t allocation_budget(KeystrokeCostWorkload workload)
{
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return 569;
    case KeystrokeCostWorkload::ordinary_middle:
        return 697;
    case KeystrokeCostWorkload::vim_insert_middle:
        return 1276;
    case KeystrokeCostWorkload::language_diagnostics:
        return 10101;
    case KeystrokeCostWorkload::split_other_document:
        return 1017;
    case KeystrokeCostWorkload::frame_after_key:
        return 6073;
    }
    std::unreachable();
}

[[nodiscard]] constexpr std::uint64_t allocated_bytes_budget(KeystrokeCostWorkload workload)
{
    switch (workload)
    {
    case KeystrokeCostWorkload::ordinary_empty:
        return 32720;
    case KeystrokeCostWorkload::ordinary_middle:
        return 45008;
    case KeystrokeCostWorkload::vim_insert_middle:
        return 447917;
    case KeystrokeCostWorkload::language_diagnostics:
        return 2891526;
    case KeystrokeCostWorkload::split_other_document:
        return 51664;
    case KeystrokeCostWorkload::frame_after_key:
        return 2114064;
    }
    std::unreachable();
}
} // namespace nenenib::tests::performance
