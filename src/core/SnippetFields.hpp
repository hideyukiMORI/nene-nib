#pragma once

#include "LspSnippetStop.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "SnippetField.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace nenenib::core
{
// 入れる字の場所（字の中の位置）を、字を入れた文書の位置 at から数えた場所の列にする（回る順の
// まま）。
[[nodiscard]] std::vector<SnippetField> snippet_fields_at(std::span<const LspSnippetStop> stops,
                                                          Offset at);

// 編集 1 つ（文書の edited の区間を inserted バイトの字に置き換えた）の後の場所の列（ADR 0200 の
// 2026-12-11 の追補・#2258）。編集が今の場所 current の中（端を含む）に無ければ値なし（穴埋めは
// 終わる）。今の場所は終わりが動き、後ろの場所は全体がずれ、今の場所を含む場所（入れ子の親）は
// 終わりが動く。今の場所の中の場所（入れ子の子）の端は、編集の前なら残り、後ろならずれ、消えた所
// に掛かれば入れた字の終わりへ寄る。同じ位置の空の場所の前後は order で決める。
[[nodiscard]] std::optional<std::vector<SnippetField>>
snippet_fields_edited(std::span<const SnippetField> fields, std::size_t current, OffsetRange edited,
                      std::size_t inserted);

// どの場所にも掛からない編集 1 つ（文書の edited の区間を inserted バイトの字に置き換えた）の後の
// 場所の列（補完の確定の追加の編集・ファイルの頭の import など・#2266 のレビュー m1）。編集の
// 終わり以後の場所は全体がずれ、前の場所は残る。編集がどれかの場所の中に掛かれば（区間が重なる・
// 空の編集が場所の中に在る）値なし。場所の端に接するだけなら掛からない。
[[nodiscard]] std::optional<std::vector<SnippetField>>
snippet_fields_aside(std::span<const SnippetField> fields, OffsetRange edited,
                     std::size_t inserted);

// キャレット caret が入っている場所（端を含む）の位置。今の場所 current が当たれば current、ほかは
// 回る順で最初に当たる場所。どれにも入っていなければ値なし。
[[nodiscard]] std::optional<std::size_t> snippet_field_holding(std::span<const SnippetField> fields,
                                                               std::size_t current, Offset caret);
} // namespace nenenib::core
