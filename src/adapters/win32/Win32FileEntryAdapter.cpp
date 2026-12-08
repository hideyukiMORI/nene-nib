#include "Win32FileEntryAdapter.hpp"

#include "FileEntryCalls.hpp"
#include "TrashCall.hpp"
#include "Utf16.hpp"

#include <expected>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::adapters::win32
{
Win32FileEntryAdapter::Win32FileEntryAdapter(Win32Worker &worker, RecycleRule rule)
    : worker_(worker), rule_(rule), shelf_(std::make_shared<TrashShelf>())
{
}

// 走っている仕事は棚を持ったまま終わる。合図はもう呼ばない。
Win32FileEntryAdapter::~Win32FileEntryAdapter()
{
    shelf_->close();
}

void Win32FileEntryAdapter::bind(std::function<void()> arrived)
{
    shelf_->bind(std::move(arrived));
}

std::expected<core::FilePath, application::FileEntryFailure>
Win32FileEntryAdapter::create_file(const core::FilePath &folder, std::string_view name)
{
    return create_file_in(folder, name);
}

std::expected<core::FilePath, application::FileEntryFailure>
Win32FileEntryAdapter::create_folder(const core::FilePath &folder, std::string_view name)
{
    return create_folder_in(folder, name);
}

std::expected<core::FilePath, application::FileEntryFailure>
Win32FileEntryAdapter::rename(const core::FilePath &path, std::string_view name)
{
    return rename_entry(path, name);
}

// 経路を Win32 の形にできなければシェルを呼ばずに失敗を置く（合図は同じ道で届く）。止める合図が
// 来ていれば送らずに cancelled を置く（頼みには必ず 1 つの結果が返る）。
void Win32FileEntryAdapter::trash(application::TrashRequest request)
{
    worker_.post(
        [shelf = shelf_, rule = rule_, request = std::move(request)](const std::stop_token &stop)
        {
            const auto wide = core::to_utf16(request.path.text());
            std::expected<void, application::FileEntryFailure> result =
                std::unexpected(application::FileEntryFailure::cancelled);
            if (!wide.has_value() || wide.value().empty())
            {
                result = std::unexpected(application::FileEntryFailure::invalid_name);
            }
            else if (!stop.stop_requested())
            {
                result = trash_in_shell(wide.value(), rule);
            }
            shelf->deliver({.ticket = request.ticket, .path = request.path, .result = result});
        });
}

std::vector<application::TrashOutcome> Win32FileEntryAdapter::collect()
{
    return shelf_->take();
}
} // namespace nenenib::adapters::win32
