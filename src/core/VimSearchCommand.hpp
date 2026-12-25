#pragma once

#include "VimPattern.hpp"
#include "VimPatternCase.hpp"
#include "VimPatternFailure.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchOffset.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// 検索の行の 1 つ目の検索を字面で切り分けた形（Vim の do_search の読み・#2469）。
// pattern は区切りの前の字のまま、closed は閉じる区切りがあったか（`//` は空で閉じた形で、`/` と
// 違って前の足しを捨てる）、offset は区切りにぴったり続く足し、next は足しの後ろの `;` の後ろ
// （`/foo/;/bar/` の `/bar/`）。足しの後ろのほかの字は Vim と同じく読み捨てる。
// 借用なので、読んだ行より長く持たない。
struct VimSearchCommand
{
    std::string_view pattern;
    bool closed;
    std::optional<VimSearchOffset> offset;
    std::optional<std::string_view> next;
};

[[nodiscard]] VimSearchCommand vim_search_command(std::string_view text,
                                                  VimSearchDirection direction) noexcept;

// text の先頭の足しの数（`+` `-` `+N` `-N` `N`）と、その長さ。数でなければ 0 と 0。大きすぎる数は
// 飽和させる。検索の鍵と Ex の番地（`:/foo/+1`）が共用する。
[[nodiscard]] std::pair<std::int64_t, std::size_t>
vim_search_amount(std::string_view text) noexcept;

// 切り分けた pattern を照合器の値にする。閉じない `[` の後ろの区切りは Vim ではパターンの字なので
// （`/a[/e` は `a[/e` を探す・実測）、逃がしてから読む。ほかは VimPattern::parse のまま。
[[nodiscard]] std::expected<VimPattern, VimPatternFailure>
vim_search_pattern(std::string_view pattern, VimSearchDirection direction,
                   VimPatternCase letter_case);
} // namespace nenenib::core
