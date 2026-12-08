#pragma once

namespace nenenib::core::detail
{
// Vim の option の名前の字（do_set の名前は英数字の並び）。`:set` の読み（ExResult.cpp）と
// 'whichwrap' の読み（ExWhichWrapOption.cpp）が共用する 1 本（#2213 のレビュー n3）。
[[nodiscard]] constexpr bool ex_option_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9');
}
} // namespace nenenib::core::detail
