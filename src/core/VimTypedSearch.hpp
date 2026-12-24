#pragma once

#include "Offset.hpp"
#include "TextBuffer.hpp"
#include "VimPattern.hpp"
#include "VimPatternCase.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchSnapshot.hpp"
#include "VimTypedLanding.hpp"
#include "VimTypedRequest.hpp"

#include <optional>
#include <string_view>

namespace nenenib::core
{
// 検索の行を前から順に流す 1 本。検索の鍵と打っている間の preview が共用する。last は直前の検索。
[[nodiscard]] VimTypedLanding vim_typed_landing(const TextBuffer &text,
                                                const std::optional<VimSearchSnapshot> &last,
                                                const VimTypedRequest &request);

// 打っている間に見せる当たりの始まり（最後の検索の足しは当てない・Vim の SEARCH_NOOF）。無ければ
// 値なし。
[[nodiscard]] std::optional<Offset> vim_typed_match(const TextBuffer &text,
                                                    const std::optional<VimSearchSnapshot> &last,
                                                    const VimTypedRequest &request);

// 打っている間に塗るパターン（`;` で連ねた最後の検索のパターン・空なら 1 つ前か直前の検索）。本文は
// 見ない。解析できない・`;` の後ろに `/` `?` が無い・使い直す検索が無いなら値なし。
[[nodiscard]] std::optional<VimPattern>
vim_typed_pattern(const std::optional<VimSearchSnapshot> &last, std::string_view text,
                  VimSearchDirection direction, VimPatternCase letter_case);

// `;` の後ろの検索の向き（`/` か `?`）。ほかの字と空は値なし（E386）。
[[nodiscard]] std::optional<VimSearchDirection>
vim_chained_direction(std::string_view text) noexcept;
} // namespace nenenib::core
