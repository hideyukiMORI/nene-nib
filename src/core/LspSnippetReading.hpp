#pragma once

#include "LspSnippet.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

namespace nenenib::core
{
// lsp_snippet の読みの途中（LspSnippet.cpp だけが使う・#2258）。out は読んだ平文と場所、opens は
// 開いている `${N:` / `${NAME:`（番号・中身の始まり・印が現れた順・変数は番号なし）、order は次の印
// の順、deepest は開いた印の最も深い数。公開 aggregate（CPP-003）。
struct LspSnippetReading
{
    LspSnippet out;
    std::vector<std::tuple<std::optional<std::uint32_t>, std::size_t, std::size_t>> opens;
    std::size_t order;
    std::size_t deepest;
};
} // namespace nenenib::core
