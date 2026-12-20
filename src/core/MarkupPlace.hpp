#pragma once

#include <cstdint>

namespace nenenib::core
{
// キャレットの所の字句の場所（#2366・ADR 0201 の 2026-12-18 の追補 3・#2128 の段 2 で Emmet の
// Tab と閉じタグの共用の名前に改めた・ADR 0209 の決定 2）。構文の色の字句器の状態から
// markup_place が決める。Emmet の Tab が広げるのも閉じタグを入れるのも text だけ（Emmet の PHP の
// コードは #2366 の決め 6・閉じタグの `</` の補いは embedded でも `<script>` `<style>` の名前だけ
// を補う）。属性の値と開きタグの中は MarkupTagScan の読みが見る。
enum class MarkupPlace : std::uint8_t
{
    // HTML のテキスト・PHP の `?>` の外・字句器の無い所。
    text,
    // `<!-- … -->` の中。
    comment,
    // `<script>` `<style>` の中身と XML の CDATA。
    embedded,
    // PHP のコード（`<?php` から `?>` まで・PHP の文字列とコメントも）。
    code
};
} // namespace nenenib::core
