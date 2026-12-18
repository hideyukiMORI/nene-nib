#pragma once

#include "SettingsVersionSixTests.hpp"

// <windows.h> の max の写しを TextBuffer より先に持ち込まないよう、型は前方宣言だけ。
namespace nenenib::adapters::win32
{
class Win32FileAdapter;
} // namespace nenenib::adapters::win32

// 実体の名前（ADR 0056 の 2026-12-18 の追補・#2352）の試験。読みのハンドル（開く道・外の変更
// の読み直し）と保存の一時ファイルのハンドルから取った最終の実パスが、junction・シンボリック
// リンク・8.3 名・大小の違いで同じになり、ハードリンクの 2 つの名前では違う。作れない形は飛ばさず
// 理由を出す。見本は呼び手の作業フォルダの nib-adapter-identity の下に書く。
namespace nenenib::tests::adapters
{
void verify_final_paths(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files);
} // namespace nenenib::tests::adapters
