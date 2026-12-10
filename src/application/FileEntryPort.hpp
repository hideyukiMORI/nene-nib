#pragma once

#include "FileEntryFailure.hpp"
#include "FilePath.hpp"
#include "TrashOutcome.hpp"
#include "TrashRequest.hpp"

#include <expected>
#include <string_view>
#include <vector>

namespace nenenib::application
{
// エクスプローラーからファイルとフォルダを作る・名前を変える・ごみ箱へ送る口（ADR 0204 の決定 5・
// ADR 0004 の型のある port・ARC-007: OS に触れるのは src/adapters/win32 だけ）。UI スレッドだけが
// 呼ぶ。
// create_file・create_folder・rename は同期（FilePort::write と同じ置き方・ADR 0010 の決定 12）。
// name は経路の 1 段（検査は core::entry_name_problem
// が先に済ませる）。成功は新しい経路。同じ名前が 在れば上書きせずに already_exists。rename
// は同じフォルダの中で名前だけを替え、大小だけの違いは 同じファイルとして替える。 trash
// は頼んですぐ戻り（ごみ箱へ送るのは adapters が裏で行う）、終わった頼みの結果は WorkCompleted
// の合図の後に collect が頼んだ順で全部返す（無ければ空）。完全に消す道は無い
// （送れない場所では消さずに not_recyclable）。起動・開く・切り替え・保存・打鍵の道では呼ばない。
class FileEntryPort
{
  public:
    FileEntryPort() = default;
    virtual ~FileEntryPort() = default;
    FileEntryPort(const FileEntryPort &) = delete;
    FileEntryPort(FileEntryPort &&) = delete;
    FileEntryPort &operator=(const FileEntryPort &) = delete;
    FileEntryPort &operator=(FileEntryPort &&) = delete;

    [[nodiscard]] virtual std::expected<core::FilePath, FileEntryFailure>
    create_file(const core::FilePath &folder, std::string_view name) = 0;
    [[nodiscard]] virtual std::expected<core::FilePath, FileEntryFailure>
    create_folder(const core::FilePath &folder, std::string_view name) = 0;
    [[nodiscard]] virtual std::expected<core::FilePath, FileEntryFailure>
    rename(const core::FilePath &path, std::string_view name) = 0;
    virtual void trash(TrashRequest request) = 0;
    [[nodiscard]] virtual std::vector<TrashOutcome> collect() = 0;
};
} // namespace nenenib::application
