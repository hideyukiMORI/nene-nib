#include "Win32SnippetAdapter.hpp"

#include "LocalSettingsPath.hpp"
#include "SnippetFolderCalls.hpp"

#include <stop_token>
#include <utility>

namespace nenenib::adapters::win32
{
std::optional<core::FilePath> local_snippet_directory()
{
    return beside_local_settings("snippets");
}

Win32SnippetAdapter::Win32SnippetAdapter(Win32Worker &worker, std::optional<core::FilePath> folder)
    : worker_(worker), folder_(std::move(folder)), shelf_(std::make_shared<SnippetShelf>())
{
}

// 走っている仕事は棚を持ったまま終わる。合図はもう呼ばない。
Win32SnippetAdapter::~Win32SnippetAdapter()
{
    shelf_->close();
}

void Win32SnippetAdapter::bind(std::function<void()> arrived)
{
    shelf_->bind(std::move(arrived));
}

// 止める合図が来ていれば読まない。置き場が分からなければ空の結果（スニペットが無いのと同じ）。
void Win32SnippetAdapter::request()
{
    worker_.post(
        [shelf = shelf_, folder = folder_](const std::stop_token &stop)
        {
            if (stop.stop_requested())
            {
                return;
            }
            shelf->deliver(folder.has_value() ? read_snippet_folder(folder.value())
                                              : core::UserSnippetBook{});
        });
}

std::optional<core::UserSnippetBook> Win32SnippetAdapter::collect()
{
    return shelf_->take();
}

void Win32SnippetAdapter::open_folder()
{
    worker_.post(
        [shelf = shelf_, folder = folder_](const std::stop_token &stop)
        {
            if (stop.stop_requested())
            {
                return;
            }
            if (!folder.has_value())
            {
                shelf->deliver_opened(
                    std::unexpected(application::SnippetFolderFailure::location_unavailable));
                return;
            }
            shelf->deliver_opened(open_snippet_folder(folder.value()));
        });
}

std::vector<std::expected<void, application::SnippetFolderFailure>>
Win32SnippetAdapter::collect_opened()
{
    return shelf_->take_opened();
}
} // namespace nenenib::adapters::win32
