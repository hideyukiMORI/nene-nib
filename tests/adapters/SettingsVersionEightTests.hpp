#pragma once

#include "SettingsVersionSevenTests.hpp"

#include <string>
#include <string_view>

// settings.v8 の codec と置き場の試験（ADR 0170 の 2026-12-09 の追補・ADR 0196 と ADR 0051 の
// 2026-12-09 の追補・#1991・#2232）。NibAdapterTests.cpp の長さの上限（CNF-014）のため分けた。数え
// 方は呼び手の expect を借りる（同じ実行の件数に入る）。
namespace nenenib::tests::adapters
{
// 今の書く形（v8）が list_space の後ろに書く 7 つの既定（Vim の字下げ・whichwrap・clipboard）。
// v8 の形の見本を組み立てる試験が共用する。
inline constexpr std::string_view v8_defaults =
    "shiftwidth=8\nexpandtab=off\nshiftround=off\nsofttabstop=0\nsmartindent=off\n"
    "whichwrap=b,s\nclipboard=unnamed\n";

// v7 の形の bytes を v8 の形にした bytes（版の行を 8 にし、list_space の行の後ろに v8_defaults を
// 足す）。
[[nodiscard]] std::string v7_as_v8(std::string_view bytes);

// v8 の codec（1.3.0 の v7 の見本を v8 の形で書き戻す・7 つの鍵の往復と拒否・欠けた鍵の既定・
// v7 以前の拒否・版の取り違え）。ファイルに触れない。
void verify_settings_v8_codec(Expect expect);
// v8 の置き場（v8 が無いときだけ 1.3.0 の v7 を厳密に読み、clipboard はオンを補う・設定を変えた
// ときだけ v8 に書いて v7 を bytes のまま残す・壊れた v8 は v7 へ戻らず保存を断る）。v8 の無い
// 置き場で呼ぶ（v7 は上書きする）。
void verify_settings_v8_files(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files,
                              const nenenib::adapters::win32::SettingsPaths &paths);
// v8 が無く v7 が壊れているときの置き場（レビュー m3）。
void verify_settings_v8_broken_v7(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files,
                                  const nenenib::adapters::win32::SettingsPaths &paths);
} // namespace nenenib::tests::adapters
