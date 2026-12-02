#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

// `:set` の数の option の値の読み（#1561）と、Vim が E487 で断る形か（#2088）。読むのは
// ExResult.cpp の `:set` の読みと ExWindowOptions.cpp だけ。
namespace nenenib::core::detail
{
// 数の値（Vim の do_set の vim_str2nr(STR2NR_ALL)）。`0x` `0X` は 16 進、`0b` `0B` は 2 進、
// 0 で始まり 8 と 9 を含まない 2 桁以上は 8 進。Vim の long（32 ビット）に収まる 0 から
// 2147483647 まで。符号と余りの字は受けない（Vim の E521・E487）。
[[nodiscard]] std::optional<std::uint64_t> number_value(std::string_view text) noexcept;
// `+=` `-=` `^=` の計算（Vim の do_set_option_numeric の OP_ADDING・OP_REMOVING・
// OP_PREPENDING）。operation が `=` なら value のまま。負と 32 ビットを超える値は値なし。
[[nodiscard]] std::optional<std::uint64_t> operated(char operation, std::uint64_t current,
                                                    std::uint64_t value) noexcept;
// 値の字が数の形（先頭の `-` を除いて number_value の基数の数字だけ）か。数の形で受けられない値
// （負・範囲の外・`-=` で負になる）は Vim の E487、数の形でない値（空・`4x`）は E521
// （Vim 9.1 の実測）。
[[nodiscard]] bool numeric_text(std::string_view text) noexcept;
} // namespace nenenib::core::detail
