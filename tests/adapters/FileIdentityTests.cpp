#include "FileIdentityTests.hpp"

#include "FinalPathTests.hpp"

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileStampAt.hpp"
#include "FileWriteMode.hpp"

#include <windows.h>

#include <optional>
#include <string>
#include <string_view>

namespace nenenib::tests::adapters
{
namespace
{
using nenenib::application::FileFailure;
using nenenib::application::FileStamp;
using nenenib::core::FilePath;

[[nodiscard]] FilePath stamp_path(std::string_view name)
{
    return FilePath::parse(name).value();
}

// 同じファイルの判定（ADR 0056 の決定 5）。大文字と小文字だけが違う絶対パスは同じ、違う
// ファイルは違う。経路の比べは短い名前（8.3）とリンクを解かない（解くのは読んだハンドルの実体の
// 名前・ADR 0056 の 2026-12-18 の追補・FinalPathTests.cpp）。
void verify_same_file(Expect expect, const nenenib::adapters::win32::Win32FileAdapter &files)
{
    const auto lower = FilePath::parse("C:\\work\\note.txt");
    const auto upper = FilePath::parse("C:\\WORK\\NOTE.TXT");
    const auto other = FilePath::parse("C:\\work\\note2.txt");
    expect(lower.has_value() && upper.has_value() && other.has_value(), "the paths parse");
    if (!lower.has_value() || !upper.has_value() || !other.has_value())
    {
        return;
    }
    expect(files.same_file(lower.value(), upper.value()),
           "paths that differ only in case are the same file");
    expect(files.same_file(lower.value(), lower.value()), "a path is the same file as itself");
    expect(!files.same_file(lower.value(), other.value()), "different paths are different files");
}

// 書いた後に返る印は、同じファイルを外から読んだ印と同じ。無いファイルは not_found、フォルダは
// unreadable。中身を書き換えると大きさか時刻のどちらかが変わる（ここでは大きさ）。
void verify_file_stamps(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files)
{
    const FilePath path = stamp_path("nib-adapter-files/stamped.txt");
    const auto written =
        files.write(path, "first").value_or(nenenib::application::WrittenFile{}).stamp;
    const auto read = files.stamp(path);
    const FileStamp held = read.value_or(FileStamp{});
    expect(written.has_value() && read.has_value() && written.value_or(FileStamp{1, 1}) == held &&
               held.size == 5,
           "the stamp a write returns is the stamp the file has afterwards");
    expect(read.has_value() &&
               nenenib::adapters::win32::file_stamp_at(L"nib-adapter-files/stamped.txt")
                       .value_or(FileStamp{1, 1}) == held,
           "the port reads the stamp through file_stamp_at");
    const auto rewritten =
        files.write(path, "second content").value_or(nenenib::application::WrittenFile{}).stamp;
    expect(rewritten.has_value() && !(rewritten.value_or(held) == held),
           "rewriting the file changes its stamp");
    const auto missing = files.stamp(stamp_path("nib-adapter-files/absent-stamp.txt"));
    expect(!missing.has_value() && missing.error() == FileFailure::not_found,
           "a file that is not there has no stamp and says not_found");
    const auto directory = files.stamp(stamp_path("nib-adapter-files"));
    expect(!directory.has_value() && directory.error() == FileFailure::unreadable,
           "a folder has no file stamp");
}
// `:r {file}`（#2320）が引く名前:
// 日本語と空白の入った相対名も、解いた名前で書いたバイトを同じ名前で 読み戻せる。
void verify_japanese_name(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files)
{
    const FilePath input = stamp_path("nib-adapter-files/../nib-adapter-files/読み込み 見本.txt");
    const auto absolute = files.resolve(input);
    expect(absolute.has_value() && absolute.value().file_name() == "読み込み 見本.txt",
           "a name with Japanese and a space resolves with the name kept");
    if (!absolute.has_value())
    {
        return;
    }
    const std::string_view bytes = "\x82\xa0";
    const auto written =
        files.write(absolute.value(), bytes, nenenib::application::FileWriteMode::create_new);
    const auto read = files.read(input, 16);
    expect(written.has_value() && read.has_value() && read.value().view() == bytes,
           "the Japanese name reads back the bytes written through the resolved name");
    expect(DeleteFileW(L"nib-adapter-files/読み込み 見本.txt") != 0, "remove our created file");
}
} // namespace

void verify_file_identity(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files)
{
    verify_same_file(expect, files);
    verify_file_stamps(expect, files);
    verify_japanese_name(expect, files);
    verify_final_paths(expect, files);
}
} // namespace nenenib::tests::adapters
