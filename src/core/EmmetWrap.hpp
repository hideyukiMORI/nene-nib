#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "TextBuffer.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 選択 selected を省略記法で包むときに置き換える区間（ADR 0201 の 2026-12-25 の追補・#2473）。VS
// Code の wrapWithAbbreviation と同じで、2 行目以降の行頭で終わる選択は前の行の終わりまで、1
// 行目の字下 げは外す（空白だけの行はそのまま）。包む字が残らなければ値なし。
[[nodiscard]] std::optional<OffsetRange> emmet_wrap_range(const TextBuffer &text,
                                                          OffsetRange selected);

// 選択が無いときに包む区間（#2509・D188・ADR 0201 の 2026-12-27 の追補 2）。caret
// の行の、行頭の字下げ と改行を除いた中身。空白だけの行は字下げの後ろの空の区間（VS Code
// は行の全部）。
[[nodiscard]] OffsetRange emmet_wrap_line(const TextBuffer &text, Offset caret);

// 包む本文を行に分けた物（改行を除く）。2 行以上なら行の終わりの空白を落とし、2 行目からは 1 行目の
// 行の字下げ base_indent と同じ頭を外す（深い字下げは残る・浅い行は同じ所まで）。
[[nodiscard]] std::vector<std::string> emmet_wrap_lines(std::string_view wrapped,
                                                        std::string_view base_indent);

// 空白だけの行か（半角の空白・Tab・CR・全角の空白・U+00A0）。暗黙の回数 `li*` はこの行を回さない。
[[nodiscard]] bool emmet_blank_line(std::string_view line) noexcept;
} // namespace nenenib::core
