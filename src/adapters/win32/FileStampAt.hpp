#pragma once

#include "FileFailure.hpp"
#include "FileHandle.hpp"
#include "FileStamp.hpp"

#include <expected>
#include <optional>
#include <string>

namespace nenenib::adapters::win32
{
// 経路のファイルの印（ADR 0202 の決定 2）。GetFileAttributesExW を 1 回読み、中身は開かない
// （OneDrive の手元に無いファイルを取り寄せない）。無い（ERROR_FILE_NOT_FOUND・
// ERROR_PATH_NOT_FOUND）は not_found、フォルダとほかの失敗（拒否・共有違反・ネットワーク）は
// unreadable。保存の前の確かめ（FilePort::stamp）と書いた後の印が共用する 1 本。経路は UTF-16。
// シンボリックリンク（tag が IO_REPARSE_TAG_SYMLINK）だけは、たどった先を FILE_READ_ATTRIBUTES で
// 開いて file_stamp_of で読む（リンク自身の印ではなく実体の印・#2329）。cloud の tag は開かない。
[[nodiscard]] std::expected<application::FileStamp, application::FileFailure>
file_stamp_at(const std::wstring &path);
// 開いたハンドルの印（決定 1）。中身を読む前に GetFileInformationByHandle で読む。file_stamp_at と
// 同じファイルで同じ値になる（adapter の試験が見る）。読めなければ値なし。
[[nodiscard]] std::optional<application::FileStamp> file_stamp_of(const FileHandle &file);
} // namespace nenenib::adapters::win32
