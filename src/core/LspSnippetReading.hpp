#pragma once

#include "LspSnippet.hpp"
#include "SnippetVariable.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::core
{
// lsp_snippet の読みの途中（LspSnippet.cpp だけが使う・#2258）。out は読んだ平文と場所、opens は
// 開いている `${N:` / `${NAME:`（番号・中身の始まり・印が現れた順・値のある変数ならその値・変数は
// 番号なし）、order は次の印の順、deepest は開いた印の最も深い数、variables は値の表（ADR 0205 の
// 決定 6・空なら変数は今までどおり消える）、overflowed は値で上限を越えたか。公開
// aggregate（CPP-003）。
struct LspSnippetReading
{
    LspSnippet out;
    std::vector<std::tuple<std::optional<std::uint32_t>, std::size_t, std::size_t,
                           std::optional<std::string_view>>>
        opens;
    std::size_t order;
    std::size_t deepest;
    std::span<const SnippetVariable> variables;
    // 変数の値を足すと lsp_snippet_text_limit を越えたか（越えたら値を足さない）。
    bool overflowed;
};
} // namespace nenenib::core
