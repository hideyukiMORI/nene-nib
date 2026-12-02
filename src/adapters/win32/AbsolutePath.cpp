#include "AbsolutePath.hpp"

#include "FileFolder.hpp"
#include "NativePath.hpp"
#include "Utf16.hpp"

#include <string>
#include <string_view>

namespace nenenib::adapters::win32
{
std::optional<core::FilePath> absolute_file_path(const std::wstring &path)
{
    // 絶対にする道は native_path と同じ full_path の 1 本（予約名を装置に写さない・#1805）。
    const std::wstring full = full_path(path);
    if (full.empty())
    {
        return std::nullopt;
    }
    // 変換できない経路（対にならないサロゲート）は空になり、FilePath::parse が拒む。
    auto parsed = core::FilePath::parse(core::to_utf8(full).value_or(std::string{}));
    if (!parsed)
    {
        return std::nullopt;
    }
    return std::move(parsed).value();
}

// 規則は core の rooted_path_text の 1 本（root を付ける前の確かめと同じ・ADR 0198 の
// 2026-12-02 の追補）。
bool rooted_path_text(std::string_view text) noexcept
{
    return core::rooted_path_text(text);
}
} // namespace nenenib::adapters::win32
