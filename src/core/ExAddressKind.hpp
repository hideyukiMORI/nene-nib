#pragma once

#include <cstdint>

namespace nenenib::core
{
// 命令が範囲の番地を何として読むか（Vim 9.1 の ex_cmds.h の ADDR_* のうち Nib の命令に要る物・
// #2343 の実測）。行でない種類はマークと検索を探さずに断る（none は E481・ほかは E16）。`;`
// はどの種類でも、読んだ数の行へカーソルを動かす。
enum class ExAddressKind : std::uint8_t
{
    // 本文の行（ADDR_LINES）。知らない命令もこれ。
    lines,
    // 数（ADDR_OTHER・`:go` `:split` など）。`.` `$` と足しは行と同じに数える。
    numbers,
    // 範囲を取らない（ADDR_NONE）。`.` `$` でも断り、省いた基点は 0。
    none,
    // タブと窓（ADDR_TABS・ADDR_WINDOWS）。`.` `$` と省いた基点はタブか窓の番号。
    places,
    // 後ろへ数えるタブ（ADDR_TABS_RELATIVE・`:tabprevious`）。`.` `$` と、基点の無い足しでも断る。
    relative_places,
    // バッファ（ADDR_BUFFERS）。`.` `$`
    // と省いた基点は在るバッファの番号で、足しも在る番号で止まる。
    buffers
};
} // namespace nenenib::core
