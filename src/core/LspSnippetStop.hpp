#pragma once

#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
// スニペットの場所 1 つ（ADR 0200 の 2026-12-11 の追補・#2258）。number は `$N` の番号（0 は最後の
// 場所）、begin と end は入れる字の中のバイトの半開区間（既定の字の範囲・空なら印の位置）、order は
// 印が本文に現れた順（同じ位置の場所どうしの前後を決める）。公開 aggregate（CPP-003）。
struct LspSnippetStop
{
    std::uint32_t number;
    std::size_t begin;
    std::size_t end;
    std::size_t order;
};
} // namespace nenenib::core
