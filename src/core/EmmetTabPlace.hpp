#pragma once

#include <cstdint>

namespace nenenib::core
{
// キャレットの所の字句の場所（#2366・ADR 0201 の 2026-12-18 の追補 3）。controller が構文の色の
// 字句器から読んで渡す。既定（VS Code と同じ）が Tab を字下げに残すのは comment と embedded だけ、
// 厳しい線（`features=emmetstrict`）は text のほかの全部。
enum class EmmetTabPlace : std::uint8_t
{
    // HTML のテキスト・PHP の `?>` の外・字句器の無い所。
    text,
    // `<!-- … -->` の中。
    comment,
    // `<script>` `<style>` の中身と XML の CDATA。
    embedded,
    // PHP のコード（`<?php` から `?>` まで・PHP の文字列とコメントも）。
    code,
    // 引用符の中（属性の値・閉じていない引用符）とコメントの役割の区間。
    quoted
};
} // namespace nenenib::core
