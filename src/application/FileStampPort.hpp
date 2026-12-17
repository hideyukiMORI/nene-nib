#pragma once

#include "FileStampBatch.hpp"
#include "FileStampRequest.hpp"

#include <vector>

namespace nenenib::application
{
// 開いているファイルの印（大きさと更新の時刻）を裏で読む口（ADR 0202 の決定 2・ADR 0004 の仕事の
// 種類ごとの port・形は FolderPort と同じで、合図を結ぶ bind は adapter が持つ）。中身は開かない。
// check は頼んですぐ戻り、前の要求はやめてよい（新しい ticket の答えだけを使う）。collect は
// WorkCompleted の合図の後に揃った答えを全部返す（無ければ空）。UI スレッドだけが呼ぶ。controller
// が 呼ぶのは窓が前面に戻った合図・`:checktime`
// と、頼んだ後の合図のときだけで、起動・開く・切り替え・ 保存・打鍵の道では呼ばない（決定 9）。
class FileStampPort
{
  public:
    FileStampPort() = default;
    virtual ~FileStampPort() = default;
    FileStampPort(const FileStampPort &) = delete;
    FileStampPort(FileStampPort &&) = delete;
    FileStampPort &operator=(const FileStampPort &) = delete;
    FileStampPort &operator=(FileStampPort &&) = delete;

    virtual void check(FileStampRequest request) = 0;
    [[nodiscard]] virtual std::vector<FileStampBatch> collect() = 0;
};
} // namespace nenenib::application
