#pragma once

namespace nenenib::application
{
// 行コメントを切り替える（#2150・ADR 0165 の追補 A4）。対象の行はキャレットと選択から controller が
// 決めるので中身は無い。使う人の操作なので keeps_tab_walk にも begin_intent
// の表にも書かない。本文を 書くので全面のプレビューの間は通さない（passes_full_preview
// に書かない）。
struct ToggleComment
{
};
} // namespace nenenib::application
