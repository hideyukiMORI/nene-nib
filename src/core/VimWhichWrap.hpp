#pragma once

#include "VimWrapKey.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// 'whichwrap'（#2213 の段 1）。行頭・行末で左右の鍵が隣の行へ移るかを、鍵ごとの旗で持つ。
// engine が読むのはこの旗の組だけで、`:set whichwrap?` が答える Vim の文字列（旗の順・重複・
// コンマの形）は application の窓の記憶が持つ（保存しない・ADR 0196 の段 1 と同じ置き場）。
// 鍵が隣の行へ移るかの判定は vim_wraps の 1 本で、鍵ごとに旗の字を比べない。
struct VimWhichWrap
{
    std::uint16_t keys = 0;
};

[[nodiscard]] constexpr bool operator==(VimWhichWrap left, VimWhichWrap right) noexcept
{
    return left.keys == right.keys;
}

// 旗の字と鍵の表（Vim の WW_ALL の字のうちコンマを除いた 9 つ）。
constexpr std::array<std::pair<char, VimWrapKey>, 9> vim_wrap_letters{{
    {'b', VimWrapKey::backspace},
    {'s', VimWrapKey::space},
    {'h', VimWrapKey::h},
    {'l', VimWrapKey::l},
    {'<', VimWrapKey::arrow_left},
    {'>', VimWrapKey::arrow_right},
    {'~', VimWrapKey::tilde},
    {'[', VimWrapKey::insert_left},
    {']', VimWrapKey::insert_right},
}};

// Vim の既定（nocompatible の 'whichwrap'）と、`&vi` の既定（Vi の値は空）。
constexpr std::string_view vim_default_which_wrap_text = "b,s";
constexpr std::string_view vi_default_which_wrap_text{};

[[nodiscard]] constexpr std::uint16_t vim_wrap_bit(VimWrapKey key) noexcept
{
    return static_cast<std::uint16_t>(1U << static_cast<unsigned>(key));
}

// 値の字のうち 'whichwrap' に置けない最初の字（Vim の did_set_whichwrap の E539）。コンマは区切り
// なので置ける。全部置ければ空。
[[nodiscard]] constexpr std::optional<char> vim_which_wrap_illegal(std::string_view text) noexcept
{
    for (const char letter : text)
    {
        bool known = letter == ',';
        for (const auto &[flag, key] : vim_wrap_letters)
        {
            known = known || flag == letter;
        }
        if (!known)
        {
            return letter;
        }
    }
    return std::nullopt;
}

// Vim の文字列の値から旗の組へ（Vim は vim_strchr(p_ww, 旗) で読むので、順と重複は効かない）。
[[nodiscard]] constexpr VimWhichWrap vim_which_wrap_of(std::string_view text) noexcept
{
    VimWhichWrap wraps;
    for (const auto &[flag, key] : vim_wrap_letters)
    {
        if (text.find(flag) != std::string_view::npos)
        {
            wraps.keys = static_cast<std::uint16_t>(wraps.keys | vim_wrap_bit(key));
        }
    }
    return wraps;
}

constexpr VimWhichWrap vim_default_which_wrap = vim_which_wrap_of(vim_default_which_wrap_text);

// 鍵 key が行頭・行末で隣の行へ移るか（判定の 1 本）。
[[nodiscard]] constexpr bool vim_wraps(VimWhichWrap wraps, VimWrapKey key) noexcept
{
    return (wraps.keys & vim_wrap_bit(key)) != 0;
}
} // namespace nenenib::core
