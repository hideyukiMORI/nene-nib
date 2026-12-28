#pragma once

#include <cstdint>

namespace nenenib::core
{
// Ex の番地の基点（Vim の get_address の部分集合・ADR 0168 の決定 1）。current は `.`、omitted は
// 基点を省いた番地（`:+2` `:,5` の空の側）で、行ではどちらもキャレットの行（`;` の後ろは前の番地の
// 行）。行を取らない命令だけが 2 つを分ける（ExAddressKind・#2343）。
// `/pat/` `?pat?` `\/` は omitted の後ろの検索（ExAddress の searches・#2084）。
enum class ExAddressBase : std::uint8_t
{
    current,
    // 基点なし。
    omitted,
    // `$`（最後の行）。
    last,
    // `%` の終わり（行では最後の行。タブと窓の命令は `$` を受けて `%` を断る）。
    whole_last,
    // 10 進の行番号。
    number,
    // `'{name}`（マークの行）。
    mark
};
} // namespace nenenib::core
