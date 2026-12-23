#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
// Vim のモードを初めてオンにしたときの問いの答え（施主決定 D170・D185・settings.v9 の鍵
// `vim_keys`・ADR 0170 の 2026-12-23 の追補・#2457）。ask はまだ聞いていない印で、v8 以前を
// 読んだときもこれ。vim は Vim の鍵に合わせる・windows は Windows の鍵に合わせる答え。いまは
// 読み書きするだけで、問いの面と答えの効き目は後の段。値が増えたら写す switch が落ちる（CPP-002）。
enum class VimKeysChoice : std::uint8_t
{
    ask,
    vim,
    windows
};

// 設定の名前（`ask` `vim` `windows`）。保存の codec が読み書きに使う 1 本。
[[nodiscard]] constexpr std::string_view vim_keys_choice_name(VimKeysChoice choice) noexcept
{
    switch (choice)
    {
    case VimKeysChoice::ask:
        return "ask";
    case VimKeysChoice::vim:
        return "vim";
    case VimKeysChoice::windows:
        return "windows";
    }
    std::unreachable();
}

// 名前の逆引き（大小を区別する）。表に無い名前は値なし。
[[nodiscard]] constexpr std::optional<VimKeysChoice>
vim_keys_choice_named(std::string_view name) noexcept
{
    for (const auto choice : {VimKeysChoice::ask, VimKeysChoice::vim, VimKeysChoice::windows})
    {
        if (vim_keys_choice_name(choice) == name)
        {
            return choice;
        }
    }
    return std::nullopt;
}
} // namespace nenenib::core
