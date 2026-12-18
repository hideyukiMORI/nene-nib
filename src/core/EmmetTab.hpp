#pragma once

#include "EmmetTabClaim.hpp"
#include "EmmetTabRequest.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// VS Code の位置の検査が遡る字の上限（`isValidLocationForEmmetAbbreviation` の 500）。
inline constexpr std::size_t emmet_tab_backtrack_limit = 500;

// 通常モードの Tab が Emmet を広げるか（#2366・ADR 0201 の 2026-12-18 の追補 3）。既定は VS Code
// （`emmet.triggerExpansionOnTab`）の `expandEmmetAbbreviation` と
// `isValidLocationForEmmetAbbreviation` と vscode-emmet-helper の `isAbbreviationValid`
// を写した線、strict はその上に設計の文書の §2 の 「Tab
// で広げる条件」を重ねた線。展開できるか（emmet_expanded）は controller が確かめる（読めな ければ
// Tab は字下げ）。取らなければ値なし。
[[nodiscard]] std::optional<EmmetTabClaim> emmet_tab_claim(const EmmetTabRequest &request);

// 省略記法が記号（`> + ^ * ( ) . # [ ] { } $ @ !`）を含むか。補完の面より Emmet を先にする
// `features=emmetfirst`（D177 の (2)）と、厳しい線の「ただの名前」の見分けが読む。
[[nodiscard]] bool emmet_symbolic(std::string_view abbreviation) noexcept;
} // namespace nenenib::core
