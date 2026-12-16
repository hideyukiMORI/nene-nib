#pragma once

#include <windows.h>

#include <string>

namespace nenenib::adapters::win32
{
// シンボリックリンクを保存と印の道でたどる 1 か所（#2329・ADR 0135 の追補 2）。
//
// 経路の属性（呼び手が既に持つ GetFileAttributesW / GetFileAttributesExW の答え）に reparse の印が
// あり、その tag が IO_REPARSE_TAG_SYMLINK のときだけ真。印が無い普通のファイルでは OS に問わない。
// OneDrive の手元に無いファイルなど、リンクでない reparse の印（cloud の tag）は偽で、今の道のまま
// （ProjectSearchEntries の tag の見分けと同じ）。tag は FindFirstFileExW で読み、中身は開かない。
[[nodiscard]] bool symbolic_link(const std::wstring &path, DWORD attributes);
// リンクをたどった先の実体の経路（GetFinalPathNameByHandleW の `\\?\` の形）。在るファイルは
// OPEN_EXISTING（FILE_READ_ATTRIBUTES）で開いて求める。先が無い（切れたリンク）ときは、先の経路に
// CREATE_NEW と FILE_FLAG_DELETE_ON_CLOSE で作ってすぐ消える形で求める（閉じると消えるので何も
// 残さない・リンクは変えない）。先のフォルダが無い・拒否・循環・フォルダへのリンクは空を返す。
[[nodiscard]] std::wstring linked_target(const std::wstring &path);
} // namespace nenenib::adapters::win32
