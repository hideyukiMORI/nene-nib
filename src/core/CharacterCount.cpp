#include "CharacterCount.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nenenib::core
{
namespace
{
constexpr std::uint64_t high_bits = 0x8080'8080'8080'8080ULL;
constexpr std::uint64_t low_seven = 0x7F7F'7F7F'7F7F'7F7FULL;
constexpr std::uint64_t every_lf = 0x0A0A'0A0A'0A0A'0A0AULL;
constexpr std::uint64_t every_cr = 0x0D0D'0D0D'0D0D'0D0DULL;
constexpr std::size_t word_bytes = sizeof(std::uint64_t);

// 8 バイトの中で pattern のバイトと等しいバイトの最上位ビット（誤りの無い形）。
[[nodiscard]] std::uint64_t bytes_equal(std::uint64_t word, std::uint64_t pattern) noexcept
{
    const std::uint64_t differ = word ^ pattern;
    return ~(((differ & low_seven) + low_seven) | differ) & high_bits;
}

// 立っているビットの数（std::popcount は MSVC STL が CPU の判定 `__isa_available` を core の外へ
// 出して ARC-003 に当たるので、足し合わせの式で数える・まとめ枝 60）。
constexpr std::uint64_t pair_bits = 0x5555'5555'5555'5555ULL;
constexpr std::uint64_t nibble_pairs = 0x3333'3333'3333'3333ULL;
constexpr std::uint64_t byte_nibbles = 0x0F0F'0F0F'0F0F'0F0FULL;
constexpr std::uint64_t every_byte = 0x0101'0101'0101'0101ULL;
constexpr unsigned top_byte_shift = 56U;

[[nodiscard]] std::size_t set_bits(std::uint64_t word) noexcept
{
    word -= (word >> 1U) & pair_bits;
    word = (word & nibble_pairs) + ((word >> 2U) & nibble_pairs);
    word = (word + (word >> 4U)) & byte_nibbles;
    return static_cast<std::size_t>((word * every_byte) >> top_byte_shift);
}

// 数えないバイト（UTF-8 の続きのバイトと LF と CR）の数を 1 バイトずつ。
[[nodiscard]] std::size_t skipped_bytes(std::string_view text) noexcept
{
    std::size_t skipped = 0;
    for (const char byte : text)
    {
        const auto unit = static_cast<std::uint8_t>(byte);
        const bool continuation = (unit & 0xC0U) == 0x80U;
        const bool line_break = unit == '\n' || unit == '\r';
        skipped += (continuation || line_break) ? 1U : 0U;
    }
    return skipped;
}
} // namespace

// 8 バイトずつ読み、続きのバイト（10xxxxxx: 最上位が 1 で次が 0）と LF・CR の印を 1 語に重ねて
// 数える（組み込み関数を使わない・1 MiB で約 0.2 ms の実測は #2349 の報告）。端は 1 バイトずつ。
std::size_t character_count(std::string_view text) noexcept
{
    std::size_t skipped = 0;
    std::size_t at = 0;
    for (; at + word_bytes <= text.size(); at += word_bytes)
    {
        std::uint64_t word = 0;
        std::memcpy(&word, text.data() + at, word_bytes);
        const std::uint64_t continuation = word & ~(word << 1U) & high_bits;
        const std::uint64_t breaks = bytes_equal(word, every_lf) | bytes_equal(word, every_cr);
        skipped += set_bits(continuation | breaks);
    }
    return text.size() - skipped - skipped_bytes(text.substr(at));
}

std::optional<std::size_t> document_character_count(const TextBuffer &text)
{
    if (text.size_bytes() > character_count_limit_bytes)
    {
        return std::nullopt;
    }
    std::size_t count = 0;
    for (const std::string_view segment : text.segments())
    {
        count += character_count(segment);
    }
    return count;
}
} // namespace nenenib::core
