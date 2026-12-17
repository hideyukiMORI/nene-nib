#include "NibrcLines.hpp"

#include <cstddef>

namespace nenenib::core
{
namespace
{
constexpr std::string_view utf8_bom = "\xEF\xBB\xBF";

[[nodiscard]] bool is_blank(char letter) noexcept
{
    return letter == ' ' || letter == '\t';
}

// 行の頭の空白と `:` を飛ばした位置（Vim は Ex の行の頭の空白と `:` を読み飛ばす）。
[[nodiscard]] std::size_t command_start(std::string_view bytes, std::size_t begin,
                                        std::size_t end) noexcept
{
    std::size_t at = begin;
    while (at < end && (is_blank(bytes[at]) || bytes[at] == ':'))
    {
        ++at;
    }
    return at;
}

// 中身の頭の字で決める種類。空白だけの行（`:` だけの行も）は blank。
[[nodiscard]] NibrcLineKind kind_of(std::string_view bytes, std::size_t command,
                                    std::size_t end) noexcept
{
    std::size_t last = end;
    while (last > command && is_blank(bytes[last - 1]))
    {
        --last;
    }
    if (last == command)
    {
        return NibrcLineKind::blank;
    }
    if (bytes[command] == '"')
    {
        return NibrcLineKind::comment;
    }
    return bytes[command] == '#' ? NibrcLineKind::hash_comment : NibrcLineKind::command;
}

// begin から始まる 1 行（改行の LF と、その前の CR を除いた終わりと次の行の頭）。
[[nodiscard]] NibrcLine line_at(std::string_view bytes, std::size_t begin, std::size_t number)
{
    const std::size_t feed = bytes.find('\n', begin);
    const std::size_t next = feed == std::string_view::npos ? bytes.size() : feed + 1;
    std::size_t end = feed == std::string_view::npos ? bytes.size() : feed;
    if (feed != std::string_view::npos && end > begin && bytes[end - 1] == '\r')
    {
        --end;
    }
    const std::size_t command = command_start(bytes, begin, end);
    return NibrcLine{number, begin, command, end, next, kind_of(bytes, command, end)};
}
} // namespace

NibrcText nibrc_lines(std::string_view bytes)
{
    NibrcText text{bytes.starts_with(utf8_bom) ? utf8_bom.size() : 0, {}};
    std::size_t begin = text.bom;
    std::size_t number = 1;
    while (begin < bytes.size())
    {
        text.lines.push_back(line_at(bytes, begin, number));
        begin = text.lines.back().next;
        ++number;
    }
    return text;
}

std::string_view nibrc_command(std::string_view bytes, const NibrcLine &line) noexcept
{
    return bytes.substr(line.command, line.end - line.command);
}
} // namespace nenenib::core
