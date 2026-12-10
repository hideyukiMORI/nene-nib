#include "EntryName.hpp"

#include "DeviceName.hpp"
#include "EntryNameProblem.hpp"
#include "Offset.hpp"
#include "Utf8.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
namespace
{
// 名前に書けない ASCII の印（制御文字は別に見る）。
constexpr std::string_view forbidden_marks = "\\/:*?\"<>|";
// UTF-16 で 2 単位になる最初のコードポイント。
constexpr char32_t first_supplementary = 0x10000;

[[nodiscard]] bool forbidden(char value) noexcept
{
    return static_cast<unsigned char>(value) < 0x20U ||
           std::ranges::any_of(forbidden_marks, [value](char listed) { return listed == value; });
}

// UTF-16 で数えた長さ（検証済みの UTF-8）。
[[nodiscard]] std::size_t utf16_length(std::string_view name) noexcept
{
    std::size_t units = 0;
    for (Offset at{0U}; at.value < name.size(); at = next_code_point(name, at))
    {
        units += code_point_at(name, at) >= first_supplementary ? 2U : 1U;
    }
    return units;
}
} // namespace

std::optional<EntryNameProblem> entry_name_problem(std::string_view name) noexcept
{
    if (name.empty())
    {
        return EntryNameProblem::empty;
    }
    if (!validate_utf8(name).has_value())
    {
        return EntryNameProblem::invalid_text;
    }
    if (name == "." || name == "..")
    {
        return EntryNameProblem::dot_name;
    }
    if (std::ranges::any_of(name, forbidden))
    {
        return EntryNameProblem::forbidden_character;
    }
    if (name.back() == '.' || name.back() == ' ')
    {
        return EntryNameProblem::trailing_dot_or_space;
    }
    if (device_name(name))
    {
        return EntryNameProblem::reserved;
    }
    if (utf16_length(name) > entry_name_limit)
    {
        return EntryNameProblem::too_long;
    }
    return std::nullopt;
}
} // namespace nenenib::core
