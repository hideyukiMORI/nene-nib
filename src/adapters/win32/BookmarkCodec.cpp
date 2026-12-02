#include "BookmarkCodec.hpp"

#include "AbsolutePath.hpp"
#include "TextLines.hpp"
#include "Utf8.hpp"

#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::FileBookmarksFailure;
using application::FileBookmarks;
using Lines = std::vector<std::string_view>;
using Paths = std::vector<core::FilePath>;

[[nodiscard]] std::expected<Paths, Failure> paths_from(const Lines &lines)
{
    Paths paths;
    paths.reserve(lines.size() - 1);
    for (std::size_t index = 1; index < lines.size(); ++index)
    {
        const std::string_view line = lines.at(index);
        auto path = core::FilePath::parse(line);
        if (!path || !rooted_path_text(line))
        {
            return std::unexpected(Failure::malformed);
        }
        paths.push_back(std::move(path).value());
    }
    return paths;
}
} // namespace

std::expected<FileBookmarks, Failure> decode_bookmarks(std::string_view bytes)
{
    auto paths = decode_bookmark_paths(bytes);
    if (!paths)
    {
        return std::unexpected(paths.error());
    }
    return FileBookmarks{std::move(paths).value()};
}

std::expected<std::string, Failure> encode_bookmarks(const FileBookmarks &bookmarks)
{
    return encode_bookmark_paths(bookmarks.files);
}

std::expected<Paths, Failure> decode_bookmark_paths(std::string_view bytes)
{
    if (bytes.size() > maximum_bookmark_bytes)
    {
        return std::unexpected(Failure::too_large);
    }
    if (bytes.starts_with("\xEF\xBB\xBF"))
    {
        bytes.remove_prefix(3);
    }
    const Lines lines = text_lines(bytes);
    const std::string_view head = lines.empty() ? std::string_view{} : lines.front();
    if (!head.starts_with("version="))
    {
        return std::unexpected(Failure::malformed);
    }
    if (head != "version=1")
    {
        return std::unexpected(Failure::unsupported_version);
    }
    if (!core::validate_utf8(bytes))
    {
        return std::unexpected(Failure::malformed);
    }
    if (lines.size() - 1 > maximum_bookmark_lines)
    {
        return std::unexpected(Failure::too_large);
    }
    return paths_from(lines);
}

std::expected<std::string, Failure> encode_bookmark_paths(const Paths &paths)
{
    if (paths.size() > maximum_bookmark_lines)
    {
        return std::unexpected(Failure::too_large);
    }
    std::string bytes = "version=1\n";
    for (const core::FilePath &path : paths)
    {
        if (!rooted_path_text(path.text()))
        {
            return std::unexpected(Failure::malformed);
        }
        bytes += path.text();
        bytes += '\n';
        if (bytes.size() > maximum_bookmark_bytes)
        {
            return std::unexpected(Failure::too_large);
        }
    }
    return bytes;
}
} // namespace nenenib::adapters::win32
