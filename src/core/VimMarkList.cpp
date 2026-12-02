#include "VimMarkList.hpp"

#include "VimJumpList.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
// a〜z の index 番目の字。
[[nodiscard]] char named_letter(std::size_t index) noexcept
{
    return static_cast<char>('a' + static_cast<int>(index));
}

void append_set(std::vector<VimMarkEntry> &listed, char name,
                const std::optional<VimMarkPosition> &at)
{
    if (at.has_value())
    {
        listed.push_back(VimMarkEntry{name, at.value()});
    }
}

// 報せの 1 行（Vim の文）。長すぎる・表示できない字面なら字面を添えない。
[[nodiscard]] DisplayText vim_message(std::string_view head, std::string_view tail)
{
    auto message = clipped_display_text(std::string(head) + std::string(tail));
    return message.has_value() ? std::move(message).value() : DisplayText::parse(head).value();
}
} // namespace

std::vector<VimMarkEntry> vim_marks_listed(const VimMarks &marks)
{
    std::vector<VimMarkEntry> listed;
    append_set(listed, '\'', marks.previous_context);
    for (std::size_t index = 0; index < vim_mark_count; ++index)
    {
        append_set(listed, named_letter(index), marks.named.at(index));
    }
    append_set(listed, '^', marks.last_insert);
    append_set(listed, '.', marks.last_change);
    return listed;
}

bool vim_marks_match(const VimMarks &marks, std::string_view names)
{
    for (const VimMarkEntry &entry : vim_marks_listed(marks))
    {
        if (std::ranges::contains(names, entry.name))
        {
            return true;
        }
    }
    return false;
}

DisplayText vim_marks_unmatched_message(std::string_view names)
{
    return vim_message("E283: No marks matching \"", std::string(names) + "\"");
}

std::string_view vim_mark_line_text(std::string_view line) noexcept
{
    while (line.starts_with(' ') || line.starts_with('\t'))
    {
        line.remove_prefix(1);
    }
    return line;
}

bool vim_mark_deletion_marked(char name, ExDelmarksRequest &request)
{
    if (name >= 'a' && name <= 'z')
    {
        request.named.at(static_cast<std::size_t>(name - 'a')) = true;
        return true;
    }
    if (name == '.')
    {
        request.last_change = true;
        return true;
    }
    if (name == '^')
    {
        request.last_insert = true;
        return true;
    }
    return false;
}

std::optional<ExDelmarksRequest> vim_delmarks_request_of(char name)
{
    ExDelmarksRequest request;
    return vim_mark_deletion_marked(name, request) ? std::optional{request} : std::nullopt;
}

VimMarks vim_marks_deleted(const VimMarks &marks, const ExDelmarksRequest &request)
{
    VimMarks deleted = marks;
    for (std::size_t index = 0; index < vim_mark_count; ++index)
    {
        if (request.every || request.named.at(index))
        {
            deleted.named.at(index).reset();
        }
    }
    if (request.every || request.last_change)
    {
        deleted.last_change.reset();
    }
    if (request.every || request.last_insert)
    {
        deleted.last_insert.reset();
    }
    if (request.every)
    {
        deleted.changes = VimJumpList{};
    }
    return deleted;
}

DisplayText vim_delmarks_refusal_message(std::string_view rest)
{
    return vim_message("E475: Invalid argument: ", rest);
}
} // namespace nenenib::core
