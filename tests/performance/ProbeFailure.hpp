#pragma once

#include <cstdint>

namespace nenenib::tests::performance
{
enum class ProbeFailure : std::uint8_t
{
    wrong_result,
    // 数えた確保が上限の表を越えた（KeystrokeAllocationBudgets.hpp・#2276）。
    over_budget
};
} // namespace nenenib::tests::performance
