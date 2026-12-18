#pragma once

#include <cstdint>

namespace nenenib::application
{
// Emmet の展開を頼んだ口（#2366・ADR 0201 の 2026-12-18 の追補 4）。listed は F1 の一覧と Ctrl+P の
// 面の `?`（言語が違えば 1 行知らせる）、key は通常モードの Ctrl+E（鍵で広げる言語でスイッチ emmet
// がオンのときだけ・ほかは何もしない）。
enum class AbbreviationAsk : std::uint8_t
{
    listed,
    key
};
} // namespace nenenib::application
