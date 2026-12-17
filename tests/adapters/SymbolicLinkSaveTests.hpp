#pragma once

#include "SettingsVersionSixTests.hpp"
#include "Win32FileAdapter.hpp"

// シンボリックリンクの経路へ保存する試験（#2329・ADR 0135 の追補 2）。ファイルのリンク・リンクの
// リンク・フォルダのリンクの下のファイル・切れたリンク（先のフォルダが在る／無い）と、リンクの経路で
// 読む印（ADR 0202）。リンクを作れない機械（開発者モードでも管理者でもない）では、その事を出力に
// 書いて飛ばす（検査の数に入れない・合格に見せない）。数え方は呼び手の expect を借りる。
namespace nenenib::tests::adapters
{
void verify_symbolic_link_saves(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files);
} // namespace nenenib::tests::adapters
