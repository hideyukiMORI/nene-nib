#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileWriteMode.hpp"
#include "SealedBytes.hpp"
#include "WriteNaming.hpp"
#include "WrittenFile.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace nenenib::application
{
// ファイルを触る唯一の入口（ADR 0010 の決定 1）。扱うのはバイト列だけで、文字コードは知らない。
// 実装は src/adapters/win32 だけが持つ（ARC-003 / ARC-007）。
// 同期で読める上限は application が決めて read の引数で渡す。値の正本は 1 つ（ARC-001 / 決定 12）。
class FilePort
{
  public:
    FilePort() = default;
    virtual ~FilePort() = default;
    FilePort(const FilePort &) = delete;
    FilePort(FilePort &&) = delete;
    FilePort &operator=(const FilePort &) = delete;
    FilePort &operator=(FilePort &&) = delete;

    // 宣言サイズ全量を取得した場合だけ成功し、途中bytesは返さない（ADR 0124）。
    // 成功値は core が予約して埋めた封印済みの列で、可変の口を持たない（ADR 0141 決定 2）。
    [[nodiscard]] virtual std::expected<core::SealedBytes, FileFailure>
    read(const core::FilePath &path, std::size_t maximum_bytes) = 0;
    // 既存の保存は replace。実際の書き込みは mode 付きの一つだけ（ADR 0067）。成功の値は書いた
    // 後のファイルの印（ADR 0202 の決定 1）と置いた名前の実体の名前（ADR 0056 の追補 #2352）で、
    // 読めなければそれぞれ値なし（保存は成功のまま）。要らない呼び手（設定・一覧・自動退避）は
    // 値を捨てる。
    [[nodiscard]] std::expected<WrittenFile, FileFailure> write(const core::FilePath &path,
                                                                std::string_view bytes)
    {
        return write(path, bytes, FileWriteMode::replace);
    }
    [[nodiscard]] std::expected<WrittenFile, FileFailure>
    write(const core::FilePath &path, std::string_view bytes, FileWriteMode mode)
    {
        return write(path, std::span<const std::string_view>(&bytes, 1), mode);
    }
    [[nodiscard]] std::expected<WrittenFile, FileFailure>
    write(const core::FilePath &path, std::span<const std::string_view> parts, FileWriteMode mode)
    {
        return write(path, parts, mode, WriteNaming::skipped);
    }
    // 断片を順に連結したbytesを書く唯一の実装口（ADR 0119）。空列/空断片も許す。
    // 列と参照先は呼出し中だけ借用し、実装は返却後に保持しない。naming が wanted のときだけ
    // 実体の名前を読む（文書の保存・ADR 0056 の 2026-12-18 の追補）。
    [[nodiscard]] virtual std::expected<WrittenFile, FileFailure>
    write(const core::FilePath &path, std::span<const std::string_view> parts, FileWriteMode mode,
          WriteNaming naming) = 0;
    [[nodiscard]] virtual std::expected<core::FilePath, FileFailure>
    resolve(const core::FilePath &path) = 0;
    // 2 つの経路が同じファイルを指すか（ADR 0056 の決定 5）。比べ方は OS の規則で、adapters が
    // 決める（Windows は大文字と小文字を区別しない序数比較）。
    [[nodiscard]] virtual bool same_file(const core::FilePath &left,
                                         const core::FilePath &right) const = 0;
    // 経路がいまフォルダとして在るか（ADR 0198 の決定 5）。root のブックマークを選んだときの 1 回
    // と、Ex の `:tabedit {file}` の族と分ける命令が無い名前を開くとき（#2251）だけが呼ぶ（一覧を
    // 作るとき・起動・ほかの開く道・打鍵の道では呼ばない）。長い経路（260
    // 字以上）は「無い」。見えない・拒まれたも「無い」。
    [[nodiscard]] virtual bool folder_exists(const core::FilePath &folder) const = 0;
    // 今のファイルの印（ADR 0202 の決定 2）。中身を開かずに属性を 1 回読む。無いファイルは
    // not_found、ほかの失敗は unreadable。呼ぶのは保存の前の確かめと、分ける命令が開けない名前か
    // を見るとき（refused_before_split・#2251）と、自動退避から戻すとき（restored_disk・#2533）だけ
    // で、起動・開く・切り替え・打鍵・自動退避の合図では呼ばない（決定 9・verify_quiet_paths が
    // 数える）。
    [[nodiscard]] virtual std::expected<FileStamp, FileFailure>
    stamp(const core::FilePath &path) const = 0;
};
} // namespace nenenib::application
