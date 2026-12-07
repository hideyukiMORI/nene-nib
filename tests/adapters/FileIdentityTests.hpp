#pragma once

#include "SettingsVersionSixTests.hpp"
#include "Win32FileAdapter.hpp"

// どのファイルか・どんな様子か（同じファイルの判定・ADR 0056 の決定 5 と、ファイルの印・ADR 0202 の
// 決定 1・2・#2166）の試験。NibAdapterTests.cpp
// の長さの上限（CNF-014）のため分けた。数え方は呼び手の expect を借りる。見本は呼び手の
// nib-adapter-files の下に書く。
namespace nenenib::tests::adapters
{
void verify_file_identity(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files);
} // namespace nenenib::tests::adapters
