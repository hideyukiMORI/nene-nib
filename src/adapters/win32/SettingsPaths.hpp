#pragma once

#include "FilePath.hpp"
#include "SettingsVersion.hpp"

#include "TextFailure.hpp"

#include <array>
#include <expected>
#include <string_view>

namespace nenenib::adapters::win32
{
// 版ごとの設定の経路。添字は SettingsVersion の値（v1 が 0）で、引くのは settings_path の 1 本。
// 書くのは newest_settings_version の経路だけで、古い版は新しい版が無いときだけ読む（ADR 0114・
// ADR 0170 の 2026-11-16 と 2026-12-23 の追補・#2457）。
struct SettingsPaths
{
    std::array<core::FilePath, settings_version_count> files;
};

[[nodiscard]] const core::FilePath &settings_path(const SettingsPaths &paths,
                                                  SettingsVersion version);
// 置き場の接頭辞（区切りまで含む）に版ごとのファイル名 `settings.v<版の字>` を足した経路の組。
// どれかの経路が検証を通らなければ、その失敗。
[[nodiscard]] std::expected<SettingsPaths, core::TextFailure>
settings_paths_in(std::string_view folder);
} // namespace nenenib::adapters::win32
