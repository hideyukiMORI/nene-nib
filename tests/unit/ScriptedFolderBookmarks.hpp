#pragma once

#include "FileBookmarksFailure.hpp"
#include "FolderBookmarkPort.hpp"
#include "FolderBookmarks.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <utility>

namespace nenenib::tests
{
using FolderBookmarksReading = std::expected<nenenib::application::FolderBookmarks,
                                             nenenib::application::FileBookmarksFailure>;

// フォルダの明示登録（folders.v1）の替え玉（ADR 0198 の決定 1）。仕込んだ読みを返し、書かれた値は
// 次の読みが返す（本物のファイルと同じ往復）。読みと書きの回数を数え、書きの失敗を仕込める。
class ScriptedFolderBookmarks final : public nenenib::application::FolderBookmarkPort
{
  public:
    explicit ScriptedFolderBookmarks(
        FolderBookmarksReading reading = nenenib::application::FolderBookmarks{})
        : reading_(std::move(reading))
    {
    }

    [[nodiscard]] FolderBookmarksReading read() override
    {
        ++reads_;
        return reading_;
    }

    [[nodiscard]] std::expected<void, nenenib::application::FileBookmarksFailure>
    write(const nenenib::application::FolderBookmarks &bookmarks) override
    {
        ++writes_;
        if (failure_.has_value())
        {
            return std::unexpected(failure_.value());
        }
        written_ = bookmarks;
        reading_ = bookmarks;
        return {};
    }

    [[nodiscard]] std::size_t reads() const noexcept
    {
        return reads_;
    }
    [[nodiscard]] std::size_t writes() const noexcept
    {
        return writes_;
    }
    // 読みと書きの和（静かな道の契約 verify_quiet_paths）。
    [[nodiscard]] std::size_t touches() const noexcept
    {
        return reads_ + writes_;
    }
    [[nodiscard]] const std::optional<nenenib::application::FolderBookmarks> &
    written() const noexcept
    {
        return written_;
    }
    // 次からの読みが返す値を仕込む（読みも書きも数えない）。
    void serve(FolderBookmarksReading reading)
    {
        reading_ = std::move(reading);
    }
    void fail(std::optional<nenenib::application::FileBookmarksFailure> failure)
    {
        failure_ = failure;
    }

  private:
    FolderBookmarksReading reading_;
    std::size_t reads_ = 0;
    std::size_t writes_ = 0;
    std::optional<nenenib::application::FolderBookmarks> written_;
    std::optional<nenenib::application::FileBookmarksFailure> failure_;
};
} // namespace nenenib::tests
