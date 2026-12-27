#pragma once

#include "SnippetFolderFailure.hpp"
#include "UserSnippetBook.hpp"

#include <expected>
#include <functional>
#include <mutex>
#include <optional>
#include <vector>

namespace nenenib::adapters::win32
{
// スニペットのフォルダの仕事と UI スレッドが共有する棚（ADR 0205 の決定 5・StartListShelf と
// RevealShelf と同じ形）。たまりは読んだ結果 1 つ（後の結果が置き換える）と、フォルダを開く頼みの
// 結果の列（頼んだ順）。たまりと「届いた」の合図を 1 つのロックで守る。仕事が shared_ptr
// で持つので、 adapter
// が先に壊れても残る。合図はたまりが空から何かありになったときだけ、ロックの外で呼ぶ。
class SnippetShelf final
{
  public:
    using Opened = std::expected<void, application::SnippetFolderFailure>;

    SnippetShelf() = default;

    // 結ぶ前に届いていた結果があれば、結んだときに 1 回知らせる（ロックの外で・#2514）。
    void bind(std::function<void()> arrived);
    // 以後の結果を受けず、合図も呼ばない（adapter が壊れるとき）。
    void close();
    void deliver(core::UserSnippetBook book);
    void deliver_opened(Opened opened);
    [[nodiscard]] std::optional<core::UserSnippetBook> take();
    [[nodiscard]] std::vector<Opened> take_opened();

  private:
    // ロックの中で、たまりが空か（合図を呼ぶかを決める）。
    [[nodiscard]] bool empty_locked() const noexcept;
    // ロックの外で合図を呼ぶ（was_empty なら）。
    void signal(const std::function<void()> &arrived) const;

    std::mutex mutex_;
    bool closed_ = false;
    std::optional<core::UserSnippetBook> book_;
    std::vector<Opened> opened_;
    std::function<void()> arrived_;
};
} // namespace nenenib::adapters::win32
