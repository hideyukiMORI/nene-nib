#pragma once

#include "Document.hpp"
#include "LineEnding.hpp"
#include "TextEncoding.hpp"

#include <cstddef>

namespace nenenib::application
{
// 退避が今の文書と同じかを決める印（ADR 0137 の決定 2 と追補 #1704）。履歴の改訂番号と、保存の形
// （文字コードと、保存の改行の形）の組。形だけを選び直しても改訂番号は進まないので、組で比べる。
// line_ending は選んでいなければ本文の改行の形で、元の形へ戻した文書は選ぶ前と同じ印になる。
// 値だけを運ぶ公開 aggregate（CPP-003）。
struct AutosaveMark
{
    std::size_t revision;
    core::TextEncoding encoding;
    core::LineEnding line_ending;
};

[[nodiscard]] inline bool operator==(const AutosaveMark &left, const AutosaveMark &right) noexcept
{
    return left.revision == right.revision && left.encoding == right.encoding &&
           left.line_ending == right.line_ending;
}

// 印を作る 1 か所（計画の比べと、頼んだ後に帳面へ覚える値の両方）。body は本文の改行の形。
[[nodiscard]] inline AutosaveMark autosave_mark_of(const Document &document, core::LineEnding body,
                                                   std::size_t revision) noexcept
{
    return AutosaveMark{revision, document.encoding, save_line_ending_of(document, body)};
}
} // namespace nenenib::application
