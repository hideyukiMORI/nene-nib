#pragma once

#include "FileEntryFailure.hpp"
#include "FileEntryPort.hpp"
#include "FilePath.hpp"
#include "RecycleRule.hpp"
#include "TrashRequest.hpp"
#include "TrashShelf.hpp"
#include "Win32Worker.hpp"

#include <expected>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace nenenib::adapters::win32
{
// エクスプローラーのファイル操作の本物（ADR 0204 の決定 5）。作る・名前を変えるは UI スレッドで
// 同期に Win32 のファイルの API を呼ぶ（FileEntryCalls）。ごみ箱へ送るはワーカーを借りて 1 仕事ずつ
// 走り（UI スレッドを止めない・Win32RevealAdapter と同じ形）、結果は棚にたまる。「届いた」の合図は
// bind で後から受け取る。rule は製品では recycle_allowed（試験だけが「いつも断る」を渡す）。
class Win32FileEntryAdapter final : public application::FileEntryPort
{
  public:
    explicit Win32FileEntryAdapter(Win32Worker &worker, RecycleRule rule = recycle_allowed);
    ~Win32FileEntryAdapter() override;
    Win32FileEntryAdapter(const Win32FileEntryAdapter &) = delete;
    Win32FileEntryAdapter(Win32FileEntryAdapter &&) = delete;
    Win32FileEntryAdapter &operator=(const Win32FileEntryAdapter &) = delete;
    Win32FileEntryAdapter &operator=(Win32FileEntryAdapter &&) = delete;

    // 合図はワーカーのスレッドから、たまりが空から 1 つ以上になったときだけ呼ばれる。
    void bind(std::function<void()> arrived);
    [[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
    create_file(const core::FilePath &folder, std::string_view name) override;
    [[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
    create_folder(const core::FilePath &folder, std::string_view name) override;
    [[nodiscard]] std::expected<core::FilePath, application::FileEntryFailure>
    rename(const core::FilePath &path, std::string_view name) override;
    void trash(application::TrashRequest request) override;
    [[nodiscard]] std::vector<application::TrashOutcome> collect() override;

  private:
    Win32Worker &worker_;
    RecycleRule rule_;
    std::shared_ptr<TrashShelf> shelf_;
};
} // namespace nenenib::adapters::win32
