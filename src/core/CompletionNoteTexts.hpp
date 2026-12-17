#pragma once

#include "CompletionDocumentation.hpp"
#include "CompletionEntry.hpp"
#include "CompletionNoteText.hpp"
#include "DisplayLanguage.hpp"
#include "Language.hpp"
#include "LspTextEdit.hpp"
#include "OffsetRange.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::core
{
// 説明の欄の確定で一緒に足す 1 行の上限（バイト・コードポイントを割らない）。
inline constexpr std::size_t completion_addition_byte_limit = 160;

// `documentation` の平文と、その中の行内コードと囲みのコードの範囲（#2337）。markdown は
// parse_markdown（ADR 0151）で読み、記号（`**` `_` `` ` `` リンクの `[](…)` 画像の `![]()` 表の `|`
// 見出しの `#`）を落とす。リンクは字だけ、画像は代わりの文（language の文）だけ、表の升の間は空白
// 2 つ、箇条書きは印と空白 1 つを前に置く。要素の間は改行 1 つ。水平線・HTML のブロック・front
// matter は出さない。読めない本文（大きすぎる）と平文はそのまま（範囲なし）。
[[nodiscard]] std::pair<std::string, std::vector<OffsetRange>>
completion_plain_documentation(const CompletionDocumentation &documentation,
                               DisplayLanguage language);

// 追加の編集の文（各編集の新しい文の空白だけでない行の前後の空白を落とし、空白 1 つで繋いだ形・
// completion_addition_byte_limit で切る）。無ければ空。
[[nodiscard]] std::string completion_addition_text(const std::vector<LspTextEdit> &edits);

// 候補の説明の欄の字の列（#2337）。LSP の答えが届いたときに 1 回だけ作る。署名（detail）は
// language の字句器で 1 回だけ読む（字句器の無い言語は単色）。署名・説明・追加の編集のどれも
// 無ければ nullptr（欄を出さない）。
[[nodiscard]] std::shared_ptr<const CompletionNoteText>
completion_note_text(const CompletionEntry &entry, Language language, DisplayLanguage shown);
} // namespace nenenib::core
