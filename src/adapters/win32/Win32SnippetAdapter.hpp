#pragma once

#include "FilePath.hpp"
#include "SnippetFolderFailure.hpp"
#include "SnippetPort.hpp"
#include "SnippetShelf.hpp"
#include "UserSnippetBook.hpp"
#include "Win32Worker.hpp"

#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace nenenib::adapters::win32
{
// 設定と同じ親の `snippets`（`%LOCALAPPDATA%/NeNeNib/snippets`・ADR 0205 の決定 1）。置き場が
// 分からなければ値なし。
[[nodiscard]] std::optional<core::FilePath> local_snippet_directory();

// 自分で登録するスニペットのフォルダを裏で読み、エクスプローラーで開く（ADR 0205 の決定 1〜5）。
// 仕事はワーカーを借り、結果は棚にたまり、「届いた」の合図は bind で後から受け取る。HWND も窓
// メッセージの番号も知らない。folder が値なしなら、読みは空の結果、開くは location_unavailable。
class Win32SnippetAdapter final : public application::SnippetPort
{
  public:
    Win32SnippetAdapter(Win32Worker &worker, std::optional<core::FilePath> folder);
    ~Win32SnippetAdapter() override;
    Win32SnippetAdapter(const Win32SnippetAdapter &) = delete;
    Win32SnippetAdapter(Win32SnippetAdapter &&) = delete;
    Win32SnippetAdapter &operator=(const Win32SnippetAdapter &) = delete;
    Win32SnippetAdapter &operator=(Win32SnippetAdapter &&) = delete;

    // 合図はワーカーのスレッドから、たまりが空から何かありになったときだけ呼ばれる。
    void bind(std::function<void()> arrived);
    void request() override;
    [[nodiscard]] std::optional<core::UserSnippetBook> collect() override;
    void open_folder() override;
    [[nodiscard]] std::vector<std::expected<void, application::SnippetFolderFailure>>
    collect_opened() override;

  private:
    Win32Worker &worker_;
    std::optional<core::FilePath> folder_;
    std::shared_ptr<SnippetShelf> shelf_;
};
} // namespace nenenib::adapters::win32
