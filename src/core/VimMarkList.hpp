#pragma once

#include "DisplayText.hpp"
#include "ExDelmarksRequest.hpp"
#include "VimMarkEntry.hpp"
#include "VimMarks.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// マークの一覧と `:delmarks`（#1932・ADR 0197 の決定 2・5）。並び・`:marks {字}` の当たり・行の
// 中身の切り方・消し方はこの 1 か所で決める（ARC-001）。

// 置いてあるマークを Vim の `:marks` の順に並べる（`'` → a〜z → `^` → `.`・Nib が持つ物だけ・
// 大文字は #1085 で a〜z の後ろに入る）。同じ行の 2 つは別の行（実測 `same-line-two`）。
[[nodiscard]] std::vector<VimMarkEntry> vim_marks_listed(const VimMarks &marks);

// `:marks {字の列}` の字の列 names に、置いてあるマークの字が 1 つでもあるか（Vim の ex_marks の
// 当たり・無ければ E283）。
[[nodiscard]] bool vim_marks_match(const VimMarks &marks, std::string_view names);

// 当たりが無い `:marks {字の列}` の報せ（`E283: No marks matching "abc"`・Vim の文のまま）。
[[nodiscard]] DisplayText vim_marks_unmatched_message(std::string_view names);

// 一覧に出す行の中身（Vim の `:marks` と同じく先頭の空白と Tab を飛ばす・実測 `tab-line`）。
[[nodiscard]] std::string_view vim_mark_line_text(std::string_view line) noexcept;

// 字 1 つのマークを消す要求 request に置く（a〜z は named・`.` は last_change・`^` は
// last_insert）。 字 → 消すマークの対応はこの 1 本で、`:delmarks` の字面と一覧の上の Ctrl+D
// の両方が通る（ARC-001）。 ほかの字は何も置かずに偽。
[[nodiscard]] bool vim_mark_deletion_marked(char name, ExDelmarksRequest &request);

// 一覧の上の Ctrl+D で字 1 つのマークを消す要求（決定 4）。消せない字（`'` など）は値なし（Vim
// と同じく E475）。
[[nodiscard]] std::optional<ExDelmarksRequest> vim_delmarks_request_of(char name);

// `:delmarks` の要求を写したマーク（決定 5）。every は a〜z・`.`・`^`・変更の列を消し、`''` と
// ジャンプの列と前の選択は残す（Vim の clrallmarks・実測 `bang-gv` `bang-gsemi`）。
[[nodiscard]] VimMarks vim_marks_deleted(const VimMarks &marks, const ExDelmarksRequest &request);

// E475 で止まった `:delmarks` の報せ（`E475: Invalid argument: c-a`・Vim の文のまま）。
[[nodiscard]] DisplayText vim_delmarks_refusal_message(std::string_view rest);
} // namespace nenenib::core
