#pragma once

#include <cstddef>
#include <string_view>
#include <utility>

namespace nenenib::adapters::win32
{
enum class SettingsVersion
{
    v1,
    v2,
    v3,
    // ADR 0170 の決定 3 の鍵の集合（ADR 0114 の追補）。1.0.0 が読み書きする版で、鍵の集合は
    // `explorer_width` までで凍結した（施主決定 D91）。
    v4,
    // v4 の全部の鍵に 1.0.0 の後の鍵を足した版（ADR 0170 の 2026-11-16 の追補・#1086）。
    v5,
    // v5 の全部の鍵にキャレットの動きの 2 つ（caret_motion・caret_motion_time）を足した版（ADR 0192
    // の 決定 1・#1933）。v5 は 1.1.0 が読み書きする版で、鍵の集合は閉じた。
    v6,
    // v6 の全部の鍵に不可視文字の 4 つ（list_eol・list_tab・list_wide_space・list_space）を足した版
    // （ADR 0193 の 2026-11-24 の追補 2・#1977）。v6 は 1.2.0
    // が読み書きする版で、鍵の集合は閉じた。
    v7,
    // v7 の全部の鍵に Vim の字下げの 5 つと whichwrap と clipboard を足した版（ADR 0170 の
    // 2026-12-09 の追補・#1991・#2232）。v7 は 1.3.0 が読み書きする版で、鍵の集合は閉じた（D129）。
    v8,
    // v8 の全部の鍵に Tab の幅 tabstop と初回の問いの答え vim_keys を足した版（ADR 0170 の
    // 2026-12-23 の追補・#2457・D185）。v8 は 1.4.0 が読み書きする版で、鍵の集合は閉じた。v9 を
    // 書く最初の公開版は 1.5.0 で、鍵の集合はまだ閉じていない。
    v9
};

// 版の数と、書く版（いちばん新しい版）。版を足すときは列挙子とこの 2 つを動かす。
inline constexpr std::size_t settings_version_count = 9;
inline constexpr SettingsVersion newest_settings_version = SettingsVersion::v9;
static_assert(std::to_underlying(newest_settings_version) + 1 == settings_version_count);

// 版の字（`version=` の値とファイル名 `settings.v<字>` の字）の 1 本（#2457）。
[[nodiscard]] constexpr std::string_view settings_version_text(SettingsVersion version) noexcept
{
    switch (version)
    {
    case SettingsVersion::v1:
        return "1";
    case SettingsVersion::v2:
        return "2";
    case SettingsVersion::v3:
        return "3";
    case SettingsVersion::v4:
        return "4";
    case SettingsVersion::v5:
        return "5";
    case SettingsVersion::v6:
        return "6";
    case SettingsVersion::v7:
        return "7";
    case SettingsVersion::v8:
        return "8";
    case SettingsVersion::v9:
        return "9";
    }
    std::unreachable();
}
} // namespace nenenib::adapters::win32
