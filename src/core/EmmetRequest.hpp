#pragma once

#include "EmmetSyntax.hpp"

#include <span>
#include <string>
#include <string_view>

namespace nenenib::core
{
// 省略記法を展開する頼み（ADR 0201 の決定 1・4）。indent は字下げの 1 段（controller が Vim の
// 字下げの値 VimIndent から作る）、base_indent は展開した所の行の字下げで、2 行目からの各行の頭に
// 付ける（上流の output.baseIndent）。newline は文書の改行の形（TextBuffer の LineEnding）。
// wrapped は包む本文の行（#2473・上流の options.text・空なら包まない）。
// 欄は互いに独立して写すだけなので公開 aggregate（CPP-003）。
struct EmmetRequest
{
    std::string_view abbreviation;
    EmmetSyntax syntax;
    std::string_view indent;
    std::string_view base_indent;
    std::string_view newline;
    std::span<const std::string> wrapped = {};
};
} // namespace nenenib::core
