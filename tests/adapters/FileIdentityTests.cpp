#include "FileIdentityTests.hpp"

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FileStampAt.hpp"

#include <optional>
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
// ファイルは違う。短い名前（8.3）とリンクは解かない（ADR の「残る穴」）。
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
    const auto written = files.write(path, "first").value_or(std::nullopt);
    const auto read = files.stamp(path);
    const FileStamp held = read.value_or(FileStamp{});
    expect(written.has_value() && read.has_value() && written.value_or(FileStamp{1, 1}) == held &&
               held.size == 5,
           "the stamp a write returns is the stamp the file has afterwards");
    expect(read.has_value() &&
               nenenib::adapters::win32::file_stamp_at(L"nib-adapter-files/stamped.txt")
                       .value_or(FileStamp{1, 1}) == held,
           "the port reads the stamp through file_stamp_at");
    const auto rewritten = files.write(path, "second content").value_or(std::nullopt);
    expect(rewritten.has_value() && !(rewritten.value_or(held) == held),
           "rewriting the file changes its stamp");
    const auto missing = files.stamp(stamp_path("nib-adapter-files/absent-stamp.txt"));
    expect(!missing.has_value() && missing.error() == FileFailure::not_found,
           "a file that is not there has no stamp and says not_found");
    const auto directory = files.stamp(stamp_path("nib-adapter-files"));
    expect(!directory.has_value() && directory.error() == FileFailure::unreadable,
           "a folder has no file stamp");
}
} // namespace

void verify_file_identity(Expect expect, nenenib::adapters::win32::Win32FileAdapter &files)
{
    verify_same_file(expect, files);
    verify_file_stamps(expect, files);
}
} // namespace nenenib::tests::adapters
