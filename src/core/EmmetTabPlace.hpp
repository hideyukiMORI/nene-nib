#pragma once

#include <cstdint>

namespace nenenib::core
{
// キャレットの所の字句の場所（#2366・ADR 0201 の 2026-12-18 の追補 3）。controller が構文の色の
// 字句器から読んで渡す。Tab で広げるのは text だけ（既定も厳しい線も・PHP のコードは VS Code の
// 振る舞いをソースで決められないので広げない側・#2366 の決め 6）。属性の値と開きタグの中は
// emmet_tab_claim の遡りが見る。
enum class EmmetTabPlace : std::uint8_t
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
