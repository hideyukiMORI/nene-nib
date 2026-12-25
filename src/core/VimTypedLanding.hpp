#pragma once

#include "VimSearchNotice.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimTypedPlace.hpp"

#include <expected>
#include <optional>

namespace nenenib::core
{
// 検索の行 1 本（`/foo/e;?bar?`）を流した答え（#2469・Vim の do_search）。search
// は直前の検索の新しい 値で、途中の検索で失敗してもそこまでの値を持つ（空は直前の検索が無い `//` の
// E35 だけ）。
struct VimTypedLanding
{
    std::optional<VimSearchSnapshot> search;
    std::expected<VimTypedPlace, VimSearchNotice> place;
};
} // namespace nenenib::core
