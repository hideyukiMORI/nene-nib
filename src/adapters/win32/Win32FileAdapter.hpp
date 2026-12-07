#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileStamp.hpp"
#include "SealedBytes.hpp"

#include <windows.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace nenenib::adapters::win32
{
// ファイルを触る唯一の場所（ARC-003 / ARC-007 / ADR 0010 の決定 1・6）。文字コードは知らない。
// 書き込みは同じフォルダの一時ファイルに書いてから置き換えるので、途中で落ちても元は残る。
// 一時ファイルの名前はプロセスで 1 つの連番を含み、残骸は成功した保存の後に回収する（#1689）。
// 読める上限は application が引数で渡す。書き込みに上限は無い（入力を失わせない）。
class Win32FileAdapter final : public application::FilePort
{
  public:
    using application::FilePort::write;
    [[nodiscard]] std::expected<core::SealedBytes, application::FileFailure>
    read(const core::FilePath &path, std::size_t maximum_bytes) override;
    // 置き換えが成功した後に目的の経路の印を読んで返す（ADR 0202 の決定 1）。
    [[nodiscard]] std::expected<std::optional<application::FileStamp>, application::FileFailure>
    write(const core::FilePath &path, std::span<const std::string_view> parts,
          application::FileWriteMode mode) override;
    [[nodiscard]] std::expected<core::FilePath, application::FileFailure>
    resolve(const core::FilePath &path) override;
    // 経路は absolute_file_path が作った絶対パス。大文字と小文字を区別しない序数比較で比べる。
    // 短い名前（8.3）とリンクは解かない（ADR 0056 の「残る穴」）。
    [[nodiscard]] bool same_file(const core::FilePath &left,
                                 const core::FilePath &right) const override;
    // GetFileAttributesW の 1 回。失敗（無い・拒まれた・経路が変換できない）は「無い」。
    [[nodiscard]] bool folder_exists(const core::FilePath &folder) const override;
    // file_stamp_at の 1 本（ADR 0202 の決定 2）。
    [[nodiscard]] std::expected<application::FileStamp, application::FileFailure>
    stamp(const core::FilePath &path) const override;
};
} // namespace nenenib::adapters::win32
