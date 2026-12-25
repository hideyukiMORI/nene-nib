#pragma once

#include "Offset.hpp"
#include "TextBuffer.hpp"

#include <optional>

namespace nenenib::core
{
// 行をまたいで 1 文字ずつ歩く Vim の 4 つの関数（ADR 0031・#2469 でテキストオブジェクトと検索の
// 足しが共用）。1 文字は ADR 0053 の単位で、行の内容の終わりは Vim が NUL を置く桁。

// Vim の inc()。行の内容の終わりへ、そこからは次の行の先頭へ。本文が尽きたら nullopt。
[[nodiscard]] std::optional<Offset> vim_incremented(const TextBuffer &text, Offset at);

// Vim の incl()。空でない行の内容の終わりは飛ばして、次の行の先頭まで進む。
[[nodiscard]] std::optional<Offset> vim_incremented_to_text(const TextBuffer &text, Offset at);

// Vim の dec()。行の先頭からは前の行の内容の終わり（NUL の桁）へ。本文の先頭では nullopt。
[[nodiscard]] std::optional<Offset> vim_decremented(const TextBuffer &text, Offset at);

// Vim の decl()。空でない行の内容の終わりは飛ばして、その行の最後の文字まで戻る。
[[nodiscard]] std::optional<Offset> vim_decremented_to_text(const TextBuffer &text, Offset at);
} // namespace nenenib::core
