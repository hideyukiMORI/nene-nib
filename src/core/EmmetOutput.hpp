#pragma once

#include "EmmetRequest.hpp"
#include "LspSnippetStop.hpp"

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// 出力を書いている途中の値（ADR 0201 の決定 3）。上流の emmet の出力の流れ（output stream と walk
// state）と同じ欄で、level は今の字下げの段、field は次の跳び先の番号の起点（上流の state.field）。
// 跳び先は番号が最も小さい物（同じ番号なら先に書いた物）を jump_* に残し、書いた順の列を stops に
// 足す（同じ番号は最初の 1 つ・lsp_snippet_stop_limit を越えたら stops_overflowed を立てて足すのを
// やめる）。blanks は包む文字を置いても空だった要素の数、blank_at は最初のその中の位置（#2509・
// #2551）。hollow_at は包む文字を置かない空の要素の、最初の中の位置。EmmetRender.cpp だけが使う。
struct EmmetOutput
{
    EmmetRequest request;
    std::string text;
    std::ptrdiff_t level = 0;
    std::size_t field = 1;
    std::size_t jump_index = std::numeric_limits<std::size_t>::max();
    std::size_t jump_begin = 0;
    std::size_t jump_end = 0;
    std::vector<LspSnippetStop> stops;
    bool stops_overflowed = false;
    std::size_t blanks = 0;
    std::size_t blank_at = 0;
    std::optional<std::size_t> hollow_at = std::nullopt;
};
} // namespace nenenib::core
