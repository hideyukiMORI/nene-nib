#pragma once

#include "OffsetRange.hpp"

#include <cstddef>

namespace nenenib::core
{
// 穴埋めの場所 1 つを文書の上に置いたもの（ADR 0200 の 2026-12-11 の追補・#2258）。range は文書の
// バイトの半開区間（既定の字の範囲・空ならその位置）、order は印が本文に現れた順（同じ位置の場所
// どうしの前後を決める）。公開 aggregate（CPP-003）。
struct SnippetField
{
    OffsetRange range;
    std::size_t order;
};
} // namespace nenenib::core
