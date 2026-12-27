#pragma once

namespace nenenib::application
{
// Emmet で包む（#2473・ADR 0201 の 2026-12-25 の追補・操作 wrap_abbreviation）。入力行
// 「包む省略記法: 」を開き、その確定（SubmitCommand）が選択を、無ければ今の行を包む（#2509・追補
// 2）。使う人の操作なので
// keeps_tab_walk にも begin_intent
// の表にも書かない。本文を書く操作の入口なので全面のプレビューの間は通さない （passes_full_preview
// に書かない）。
struct WrapAbbreviation
{
};
} // namespace nenenib::application
