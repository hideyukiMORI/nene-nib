#pragma once

#include "FilePath.hpp"
#include "SnippetFolderFailure.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetProblem.hpp"

#include <expected>
#include <string>

namespace nenenib::adapters::win32
{
// スニペットのフォルダの OS の呼び出し（ADR 0205 の決定 1〜5・worker の仕事の中で呼ぶ）。経路は
// native_path を通して開く（長いパス・予約名）。
// - read_snippet_folder: フォルダの中のスニペットのファイル（core::user_snippet_file）を名前の
//   バイトの順に並べ、上限（core::user_snippet_file_limit）までを読んで core::user_snippet_book へ
//   渡す。上限を越えた次の 1 つは読まずに too_many_files として渡す。フォルダが無ければ空の結果
//   （作らない）、フォルダを読めなければ空の結果に unreadable の知らせ 1 つ。
// - snippet_file_bytes: 1 ファイルを丸ごと読む（ディスクのファイルだけ・上限
//   core::user_snippet_file_bytes を越えれば読まずに too_large・読めなければ unreadable）。
// - open_snippet_folder: フォルダを（無ければ親の `%LOCALAPPDATA%/NeNeNib` から作ってから）
//   エクスプローラーで開く。作れない・開けなければ failed。
[[nodiscard]] core::UserSnippetBook read_snippet_folder(const core::FilePath &folder);
[[nodiscard]] std::expected<std::string, core::UserSnippetProblem>
snippet_file_bytes(const std::wstring &native);
[[nodiscard]] std::expected<void, application::SnippetFolderFailure>
open_snippet_folder(const core::FilePath &folder);
} // namespace nenenib::adapters::win32
