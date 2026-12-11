#pragma once

#include "KeystrokeCostWorkload.hpp"
#include "ProbeFailure.hpp"
#include "TimingPort.hpp"

#include <cstdint>
#include <expected>
#include <string>

namespace nenenib::tests::performance
{
[[nodiscard]] std::string keystroke_cost_input(KeystrokeCostWorkload workload);
// 暖機の後の counted_keys 打鍵（frame_after_key は frame）の確保を数えて標準エラーに書き、上限を
// 越えたら over_budget を返す（上限で判定するのは上限を採った構成だけ・#2276）。
[[nodiscard]] std::expected<std::uint64_t, ProbeFailure>
keystroke_cost(KeystrokeCostWorkload workload, const std::string &input,
               application::TimingPort &timing);
} // namespace nenenib::tests::performance
