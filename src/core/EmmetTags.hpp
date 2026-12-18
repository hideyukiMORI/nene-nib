#pragma once

#include <string_view>

namespace nenenib::core
{
// Emmet の出力の形を決める HTML の表（ADR 0201 の決定 3）。値は上流の emmet 2.4.11 の既定の設定
// （inlineElements・output.booleanAttributes）と省いたタグの表（elementMap）と同じ。名前の大小は
// 区別しない（上流は小文字にして比べる）。
// 行内の要素か（同じ行に並べる要素・`a` `span` `img` など）。
[[nodiscard]] bool emmet_inline_element(std::string_view name) noexcept;
// 値を書かないと名前を値にする真偽の属性か（`disabled` → `disabled="disabled"`）。
[[nodiscard]] bool emmet_boolean_attribute(std::string_view name) noexcept;
// 名前を省いた要素（`.a`）の名前。親が表にあればその値（`ul` → `li`）、親が行内の要素なら `span`、
// ほかは `div`。parent は最も近い名前のある祖先の名前で、無ければ空。
[[nodiscard]] std::string_view emmet_implicit_name(std::string_view parent) noexcept;
// HTML の要素の名前か（HTML Living Standard の要素の索引・大小を区別しない）。Tab の厳しい線
// （`features=emmetstrict`・#2366）が「ただの名前」を広げるかを決める表で、出力の形には使わない。
[[nodiscard]] bool emmet_html_element(std::string_view name) noexcept;
} // namespace nenenib::core
