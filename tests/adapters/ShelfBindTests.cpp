// Issue #2514: 裏の仕事の結果を置く棚が、合図の受け口を結ぶ（bind）前に届いた結果を、結んだときに
// 1 回だけ知らせることを棚ごとに試す。最初の frame で頼んだ仕事が、起動の途中の箱で止まっている間に
// 済むと、この順になる。棚を直に触るので、ワーカーも時刻もファイルも使わない。起動の一覧と
// スニペットは、本物のワーカーを通した同じ順の試験が各 adapter の試験にもある。
#include "DocumentReadShelf.hpp"
#include "FilePath.hpp"
#include "FileStampShelf.hpp"
#include "FolderShelf.hpp"
#include "ImageShelf.hpp"
#include "LanguageRootShelf.hpp"
#include "LinkOpenShelf.hpp"
#include "MarkdownShelf.hpp"
#include "PreviewShelf.hpp"
#include "ProjectSearchShelf.hpp"
#include "RevealShelf.hpp"
#include "ServerSearchShelf.hpp"
#include "SnippetShelf.hpp"
#include "StartListShelf.hpp"
#include "TrashShelf.hpp"

// windows.h を読み込む棚は、std::max を使う core のヘッダーの後に置く（max のマクロ）。
#include "AutosaveShelf.hpp"

#include <cstddef>
#include <cstdio>
#include <expected>
#include <optional>

namespace
{
namespace application = nenenib::application;
namespace core = nenenib::core;
namespace win32 = nenenib::adapters::win32;

std::size_t &failures()
{
    static std::size_t count = 0;
    return count;
}

std::size_t &checks()
{
    static std::size_t count = 0;
    return count;
}

void expect(bool condition, const char *shelf, const char *message)
{
    ++checks();
    if (!condition)
    {
        ++failures();
        std::fprintf(stderr, "FAIL: %s: %s\n", shelf, message);
    }
}

[[nodiscard]] core::FilePath some_path()
{
    return core::FilePath::parse("C:\\work\\a.txt").value();
}

// put は結果を 1 つ置き、take は置いてある結果を全部引き取る。
template <typename Shelf, typename Put, typename Take>
void verify_early_result(const char *name, Shelf &shelf, Put put, Take take)
{
    std::size_t signals = 0;
    put(shelf);
    put(shelf);
    shelf.bind([&signals] { ++signals; });
    expect(signals == 1, name, "results that arrived before the bind are told once");
    take(shelf);
    shelf.bind([&signals] { ++signals; });
    expect(signals == 1, name, "binding with nothing waiting tells nothing");
    put(shelf);
    expect(signals == 2, name, "a result after the bind is told once");
    shelf.bind(nullptr);
    expect(signals == 2, name, "binding no receiver with a result waiting tells nothing");
}

constexpr auto deliver_nothing = [](auto &shelf) { shelf.deliver({}); };
constexpr auto take_all = [](auto &shelf) { static_cast<void>(shelf.take()); };

void verify_answer_shelves()
{
    win32::StartListShelf start_lists;
    verify_early_result("StartListShelf", start_lists, deliver_nothing, take_all);
    win32::ServerSearchShelf servers;
    verify_early_result("ServerSearchShelf", servers, deliver_nothing, take_all);
    win32::FileStampShelf stamps;
    verify_early_result("FileStampShelf", stamps, deliver_nothing, take_all);
    win32::LinkOpenShelf links;
    verify_early_result("LinkOpenShelf", links, deliver_nothing, take_all);
    win32::RevealShelf reveals;
    verify_early_result("RevealShelf", reveals, deliver_nothing, take_all);
    win32::MarkdownShelf markdown;
    verify_early_result("MarkdownShelf", markdown, deliver_nothing, take_all);
    win32::LanguageRootShelf roots;
    verify_early_result(
        "LanguageRootShelf", roots, [](win32::LanguageRootShelf &shelf)
        { shelf.deliver({{some_path(), core::Language::cpp, std::nullopt}, std::nullopt}); },
        take_all);
    win32::TrashShelf trash;
    verify_early_result(
        "TrashShelf", trash, [](win32::TrashShelf &shelf) { shelf.deliver({0, some_path(), {}}); },
        take_all);
}

// たまりが 2 つある棚は、どちらに先に届いていても知らせる。
void verify_snippet_shelf()
{
    win32::SnippetShelf books;
    verify_early_result("SnippetShelf (book)", books, deliver_nothing, take_all);
    win32::SnippetShelf opened;
    verify_early_result(
        "SnippetShelf (opened)", opened,
        [](win32::SnippetShelf &shelf) { shelf.deliver_opened({}); },
        [](win32::SnippetShelf &shelf) { static_cast<void>(shelf.take_opened()); });
}

// 今の世代の結果だけを受ける棚。
void verify_generation_shelves()
{
    constexpr auto deliver_current = [](auto &shelf)
    { static_cast<void>(shelf.deliver(shelf.renew(1), {})); };
    win32::PreviewShelf previews;
    verify_early_result("PreviewShelf", previews, deliver_current, take_all);
    win32::ProjectSearchShelf searches;
    verify_early_result("ProjectSearchShelf", searches, deliver_current, take_all);
    win32::FolderShelf folders(1, 1, 1);
    verify_early_result(
        "FolderShelf", folders, [](win32::FolderShelf &shelf)
        { static_cast<void>(shelf.deliver(shelf.renew(), {})); }, take_all);
}

// 頼みを先に数える棚。
void verify_requested_shelves()
{
    win32::ImageShelf images;
    verify_early_result(
        "ImageShelf", images,
        [](win32::ImageShelf &shelf)
        {
            shelf.reserve();
            shelf.deliver({});
        },
        take_all);
    win32::DocumentReadShelf reads;
    verify_early_result(
        "DocumentReadShelf", reads,
        [](win32::DocumentReadShelf &shelf)
        {
            shelf.start(1);
            shelf.finish({1, std::unexpected(application::FileFailure::not_found)});
        },
        take_all);
    win32::AutosaveShelf autosaves;
    verify_early_result(
        "AutosaveShelf", autosaves, [](win32::AutosaveShelf &shelf) { shelf.finish({}); },
        take_all);
}
} // namespace

int main()
{
    verify_answer_shelves();
    verify_snippet_shelf();
    verify_generation_shelves();
    verify_requested_shelves();
    std::printf("Shelf bind: %zu checks, %zu failures\n", checks(), failures());
    return failures() == 0 ? 0 : 1;
}
