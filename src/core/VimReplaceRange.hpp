#pragma once

#include "EditBoundary.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "VimLineMarks.hpp"
#include "VimMarkPosition.hpp"

#include <optional>
#include <string>

namespace nenenib::core
{
// rの置換（ADR 0029）。本文とcaretはLF換算。controllerが文書の改行へ直し、1 Editにする。
// 履歴の境界は engine が決める。NORMAL と VISUAL の置換は切り、回数付き INSERT の Esc が鍵の列を
// 流し直した置き換えは INSERT の 1 単位に吸収する（#1093・VimInsertAt と同じ形）。
// マークの行を直すかも engine が決める（lines・#1360）。
struct VimReplaceRange
{
    OffsetRange range;
    std::string utf8;
    Offset caret;
    EditBoundary boundary;
    VimLineMarks lines;
    // 編集の後の本文の `'.`（と変更の列の最後の位置）。値が無ければ controller が Edit から決める
    // （vim_last_change_of）。`:sort` は Vim の changed_lines(line1, 0) の位置で、行を書き直した
    // Edit からは決まらない（行を落とした形が J に見える・#2435）。
    std::optional<VimMarkPosition> last_change = std::nullopt;
};
} // namespace nenenib::core
