#pragma once

#include "SnippetFolderFailure.hpp"
#include "SnippetPort.hpp"
#include "UserSnippetBook.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// スニペットのフォルダの口の替え玉（ADR 0205 の決定 1・2）。スレッドは持たず、ファイルもシェルも
// 触らない。呼ばれた回数を数え、collect と collect_opened が返す結果を先に仕込める（仕込んだ分は
// 次の collect が返し、その後は値なし・空）。
class ScriptedSnippets final : public nenenib::application::SnippetPort
{
  public:
    using Opened = std::expected<void, nenenib::application::SnippetFolderFailure>;

    void request() override
    {
        ++requests_;
    }

    [[nodiscard]] std::optional<nenenib::core::UserSnippetBook> collect() override
    {
        ++collects_;
        return std::exchange(book_, std::nullopt);
    }

    void open_folder() override
    {
        ++opens_;
    }

    [[nodiscard]] std::vector<Opened> collect_opened() override
    {
        ++opened_collects_;
        return std::exchange(opened_, {});
    }

    // 次の collect が返す結果を置く（数えない）。
    void serve(nenenib::core::UserSnippetBook book)
    {
        book_ = std::move(book);
    }
    // 次の collect_opened が返す結果に 1 つ足す（数えない）。
    void serve_opened(Opened opened)
    {
        opened_.push_back(opened);
    }
    [[nodiscard]] std::size_t requests() const noexcept
    {
        return requests_;
    }
    [[nodiscard]] std::size_t collects() const noexcept
    {
        return collects_;
    }
    [[nodiscard]] std::size_t opens() const noexcept
    {
        return opens_;
    }
    [[nodiscard]] std::size_t opened_collects() const noexcept
    {
        return opened_collects_;
    }
    // 口が呼ばれた回数の和（verify_quiet_paths）。
    [[nodiscard]] std::size_t touches() const noexcept
    {
        return requests_ + collects_ + opens_ + opened_collects_;
    }

  private:
    std::optional<nenenib::core::UserSnippetBook> book_;
    std::vector<Opened> opened_;
    std::size_t requests_ = 0;
    std::size_t collects_ = 0;
    std::size_t opens_ = 0;
    std::size_t opened_collects_ = 0;
};
} // namespace nenenib::tests
