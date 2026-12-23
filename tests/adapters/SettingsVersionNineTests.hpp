#pragma once

#include "SettingsVersionEightTests.hpp"

#include <string>
#include <string_view>

// settings.v9 の codec と置き場の試験（ADR 0170 の 2026-12-23 の追補・施主決定 D185・#2457）。
// NibAdapterTests.cpp の長さの上限（CNF-014）のため分けた。数え方は呼び手の expect を借りる（同じ
// 実行の件数に入る）。
namespace nenenib::tests::adapters
{
// 今の書く形（v9）が clipboard の後ろに書く 2 つの既定（Tab の幅・初回の問いの答え）。v9 の形の
// 見本を組み立てる試験が共用する。
inline constexpr std::string_view v9_defaults = "tabstop=8\nvim_keys=ask\n";

// v8 の形の bytes を v9 の形にした bytes（版の行を 9 にし、clipboard の行の後ろに v9_defaults を
// 足す）。
[[nodiscard]] std::string v8_as_v9(std::string_view bytes);

// v9 の codec（1.4.0 の v8 の見本を v9 の形で書き戻す・2 つの鍵の往復と拒否・欠けた鍵の既定・
// v8 以前の拒否・版の取り違え）。ファイルに触れない。
void verify_settings_v9_codec(Expect expect);
// v9 の置き場（v9 が無いときだけ 1.4.0 の v8 を厳密に読み、8 と ask を補う・設定を変えたときだけ
// v9 に書いて v8 を bytes のまま残す・再起動で v9 から読み戻す・壊れた v9 は v8 へ戻らず保存を
// 断る）。v9 と v8 の無い置き場で呼ぶ（v8 は上書きする）。
void verify_settings_v9_files(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files,
                              const nenenib::adapters::win32::SettingsPaths &paths);
} // namespace nenenib::tests::adapters
