#pragma once

#include <cstddef>
#include <cstdint>

namespace nenenib::core
{
// 行番号の欄が場所を取る桁の数（#1936）。6 桁（999,999 行）までは今までの幅のままで、7 桁から
// 1 桁ずつ広がる（Vim の numberwidth と同じく、桁が増えた瞬間に本文が横へ動く）。
inline constexpr std::uint8_t gutter_base_digits = 6;

// 行数 line_count の文書の欄の桁（最大の行番号の 10 進の桁・6 未満は 6）。行を歩かず、
// TextBuffer::line_count の値から割り算だけで数える。欄の幅を決める所はどれもこの 1 本を読む。
[[nodiscard]] constexpr std::uint8_t gutter_digits(std::size_t line_count) noexcept
{
    std::uint8_t digits = 1;
    for (std::size_t rest = line_count / 10; rest != 0; rest /= 10)
    {
        ++digits;
    }
    return digits < gutter_base_digits ? gutter_base_digits : digits;
}
} // namespace nenenib::core
