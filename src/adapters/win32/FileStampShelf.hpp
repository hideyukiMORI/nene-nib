#pragma once

#include "FileStampBatch.hpp"

#include <functional>
#include <mutex>
#include <vector>

namespace nenenib::adapters::win32
{
// 開いているファイルの印を裏で読む仕事と UI スレッドが共有する棚（ADR 0202 の決定 2・段 2・
// LanguageRootShelf と同じ形）。たまりは終わった要求の答えを終わった順に持つ。たまりと「届いた」の
// 合図を 1 つのロックで守る。仕事が shared_ptr で持つので、adapter
// が先に壊れても残る。合図はたまりが 空から 1 つ以上になったときだけ、ロックの外で呼ぶ。
class FileStampShelf final
{
  public:
    FileStampShelf() = default;

    // 結ぶ前に届いていた結果があれば、結んだときに 1 回知らせる（ロックの外で・#2514）。
    void bind(std::function<void()> arrived);
    // 以後の答えを受けず、合図も呼ばない（adapter が壊れるとき）。
    void close();
    void deliver(application::FileStampBatch batch);
    [[nodiscard]] std::vector<application::FileStampBatch> take();

  private:
    std::mutex mutex_;
    bool closed_ = false;
    std::vector<application::FileStampBatch> batches_;
    std::function<void()> arrived_;
};
} // namespace nenenib::adapters::win32
