#pragma once

#include "Offset.hpp"
#include "VimPatternCase.hpp"
#include "VimSearchDirection.hpp"

#include <cstddef>
#include <string_view>

namespace nenenib::core
{
// 検索の行を流す問い（#2469）。text は打った行、direction は打った鍵（`/` か `?`）、from
// は探し始める 位置、count は `;` で連ねた検索の 1 つずつに効く回数（Vim と同じ）。text は借用。
struct VimTypedRequest
{
    std::string_view text;
    VimSearchDirection direction;
    VimPatternCase letter_case;
    Offset from;
    std::size_t count;
    bool wrapscan;
};
} // namespace nenenib::core
