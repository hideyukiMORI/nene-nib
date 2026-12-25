#include "VimViewLines.hpp"

#include "DisplayLine.hpp"
#include "DisplayWidth.hpp"
#include "LineNumber.hpp"
#include "TextBuffer.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimJumpLists.hpp"
#include "VimNamedRegisters.hpp"
#include "VimNumberedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRegisterText.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr char32_t first_printable = U'\x20';
constexpr char32_t delete_character = U'\x7F';
constexpr char32_t caret_offset = U'\x40';
constexpr char32_t first_multibyte = U'\x80';
constexpr char32_t first_supplementary = 0x10000;
// 行と字を読む窓（Vim の 80 桁に足りる分・巨大な行でも行を写さない）。
constexpr std::size_t line_window = 1024;
constexpr std::size_t character_window = 64;
// Vim の ex_display は中身に 'columns' - 11 桁、dis_msg は - 6 桁、mark_line は - 16（`:ju`）と
// - 17（`:changes`）桁を使う。
constexpr std::ptrdiff_t register_margin = 11;
constexpr std::ptrdiff_t message_margin = 6;
constexpr std::size_t jump_lead = 16;
constexpr std::size_t change_lead = 17;
constexpr std::size_t jump_number_width = 2;
constexpr std::size_t change_number_width = 3;
constexpr std::size_t line_number_width = 5;
constexpr std::size_t column_number_width = 4;
constexpr std::size_t percent = 100;
constexpr unsigned hex_bits = 4;
constexpr unsigned octal_bits = 3;
constexpr char32_t hex_mask = 0xF;
constexpr char32_t octal_mask = 0x7;
constexpr std::size_t ascii_hex_width = 2;
constexpr std::size_t ascii_octal_width = 3;
constexpr std::size_t basic_hex_width = 4;
constexpr std::size_t supplementary_hex_width = 8;
constexpr std::string_view digits = "0123456789abcdef";

// 1 字の見せ方と桁の数（Vim の transchar と ptr2cells）。制御文字は `^X`、DEL は `^?`、ほかは
// 本文の表示と同じ display_line の置き換え（表示できる字はそのまま）。Tab は制御文字の枝なので、
// Tab の幅には依らない。
[[nodiscard]] std::pair<std::string, std::size_t> shown_character(char32_t value)
{
    if (value < first_printable)
    {
        return {std::string{'^', static_cast<char>(value + caret_offset)}, 2};
    }
    if (value == delete_character)
    {
        return {"^?", 2};
    }
    std::string utf8;
    append_utf8(utf8, value);
    return {display_line(utf8).text, column_advance(value, 0, TabStop::standard())};
}

// 数を右寄せの幅 width に（Vim の `%Nd`）。
[[nodiscard]] std::string padded(std::size_t value, std::size_t width)
{
    std::string text = std::to_string(value);
    if (text.size() < width)
    {
        text.insert(0, width - text.size(), ' ');
    }
    return text;
}

// 基数 2^bits の小文字の数を、少なくとも width 桁に 0 で埋める（Vim の `%02x` `%o`）。
[[nodiscard]] std::string radix_text(char32_t value, unsigned bits, char32_t mask,
                                     std::size_t width)
{
    std::string text;
    do
    {
        text.insert(text.begin(), digits.at(static_cast<std::size_t>(value & mask)));
        value >>= bits;
    } while (value != 0);
    if (text.size() < width)
    {
        text.insert(0, width - text.size(), '0');
    }
    return text;
}

// 行の頭から 1 行分の桁 budget に収まるだけ（Vim の ex_display の内側の for と dis_msg）。budget
// は使った分だけ減り、収まらない字で負になる。
void append_clipped(std::string &out, std::string_view line, std::ptrdiff_t &budget)
{
    std::size_t at = 0;
    while (at < line.size())
    {
        auto [shown, cells] = shown_character(code_point_at(line, Offset{at}));
        budget -= static_cast<std::ptrdiff_t>(cells);
        if (budget < 0)
        {
            return;
        }
        out += shown;
        at = next_code_point(line, Offset{at}).value;
    }
}

// レジスタの中身（Vim の ex_display）。行の間は `^J`、行単位は最後にも `^J`。
[[nodiscard]] std::string register_content(const VimRegister &value)
{
    std::string_view rest = value.text;
    if (value.kind == VimRegisterKind::lines && rest.ends_with('\n'))
    {
        rest.remove_suffix(1);
    }
    std::ptrdiff_t budget = static_cast<std::ptrdiff_t>(vim_view_columns) - register_margin;
    std::string out;
    bool first = true;
    while (budget > 1)
    {
        const std::size_t end = rest.find('\n');
        if (!first)
        {
            out += "^J";
            budget -= 2;
        }
        first = false;
        append_clipped(out, rest.substr(0, end), budget);
        if (end == std::string_view::npos)
        {
            break;
        }
        rest.remove_prefix(end + 1);
    }
    if (budget > 1 && value.kind == VimRegisterKind::lines)
    {
        out += "^J";
    }
    return out;
}

[[nodiscard]] char register_type(VimRegisterKind kind) noexcept
{
    switch (kind)
    {
    case VimRegisterKind::lines:
        return 'l';
    case VimRegisterKind::characters:
    case VimRegisterKind::uninitialized:
        return 'c';
    case VimRegisterKind::block:
        return 'b';
    }
    std::unreachable();
}

[[nodiscard]] std::string register_line(char name, char type, std::string content)
{
    std::string line = "  ";
    line += type;
    line += "  \"";
    line += name;
    line += "   ";
    line += content;
    return line;
}

// 名前 name のレジスタを 1 行足す（names が名前を含まない・空のレジスタは足さない）。
void append_register(std::vector<std::string> &lines, std::string_view names, char name,
                     const VimRegister &value)
{
    if ((!names.empty() && names.find(name) == std::string_view::npos) ||
        value.kind == VimRegisterKind::uninitialized)
    {
        return;
    }
    lines.push_back(register_line(name, register_type(value.kind), register_content(value)));
}

// 読むだけのレジスタ（`.` `:` `%` `/`）の 1 行（Vim の ex_display の dis_msg・1 行の桁で切る）。
// 本文が空でも足す（Vim は値があれば出す）。
void append_spoken(std::vector<std::string> &lines, std::string_view names, char name,
                   std::string_view text)
{
    if (!names.empty() && names.find(name) == std::string_view::npos)
    {
        return;
    }
    std::ptrdiff_t budget = static_cast<std::ptrdiff_t>(vim_view_columns) - message_margin;
    std::string content;
    append_clipped(content, text, budget);
    lines.push_back(register_line(name, 'c', std::move(content)));
}

// 行の中身（Vim の mark_line）。先頭の空白と Tab を飛ばし、累計の桁が limit に届く字の手前で切る。
[[nodiscard]] std::string marked_line(const TextBuffer &text, LineNumber line, std::size_t limit)
{
    if (line.value == 0 || line.value > text.line_count())
    {
        return "-invalid-";
    }
    const Offset start = text.line_start(line);
    const Offset end = text.line_end(line);
    std::string window = text.text_range(
        start, Offset{start.value + std::min(end.value - start.value, line_window)});
    window.resize(whole_code_points(window));
    std::string_view rest = window;
    while (rest.starts_with(' ') || rest.starts_with('\t'))
    {
        rest.remove_prefix(1);
    }
    std::string out;
    std::size_t used = 0;
    std::size_t at = 0;
    while (at < rest.size())
    {
        auto [shown, cells] = shown_character(code_point_at(rest, Offset{at}));
        used += cells;
        if (used >= limit)
        {
            break;
        }
        out += shown;
        at = next_code_point(rest, Offset{at}).value;
    }
    return out;
}

// `:ju` と `:changes` の共通の形（`%c %Nd %5ld %4d ` と行の中身）。
[[nodiscard]] std::vector<std::string> position_lines(const VimJumpList &list,
                                                      const TextBuffer &text,
                                                      std::size_t number_width, std::size_t lead)
{
    std::vector<std::string> lines;
    for (std::size_t at = 0; at < list.count; ++at)
    {
        const VimMarkPosition &position = list.entries.at(at);
        std::string line(1, at == list.index ? '>' : ' ');
        line += ' ';
        line += padded(at > list.index ? at - list.index : list.index - at, number_width);
        line += ' ';
        line += padded(position.line.value, line_number_width);
        line += ' ';
        line += padded(position.byte, column_number_width);
        line += ' ';
        line += marked_line(text, position.line, vim_view_columns - lead);
        lines.push_back(std::move(line));
    }
    if (list.index == list.count)
    {
        lines.emplace_back(">");
    }
    return lines;
}

// `ga` の 1 つの code point の組（Vim の do_ascii の多バイトの形）。結合文字は空白の上に描く。
void append_multibyte(std::string &out, char32_t value)
{
    if (!out.empty())
    {
        out += ' ';
    }
    out += '<';
    if (display_width(value) == DisplayWidth::zero)
    {
        out += ' ';
    }
    out += shown_character(value).first;
    out += "> ";
    out += std::to_string(static_cast<std::uint32_t>(value));
    out += ", Hex ";
    out += radix_text(value, hex_bits, hex_mask,
                      value < first_supplementary ? basic_hex_width : supplementary_hex_width);
    out += ", Octal ";
    out += radix_text(value, octal_bits, octal_mask, 1);
}
} // namespace

std::vector<std::string> vim_register_lines(const VimState &state, std::string_view names,
                                            bool clipboard, std::string_view file_name)
{
    std::vector<std::string> lines;
    append_register(lines, names, '"', state.unnamed_register.value());
    for (std::size_t at = 0; at < vim_numbered_count; ++at)
    {
        append_register(lines, names, static_cast<char>('0' + at),
                        state.numbered.registers.at(at).value());
    }
    for (std::size_t at = 0; at < vim_register_count; ++at)
    {
        append_register(lines, names, static_cast<char>('a' + at),
                        state.registers.registers.at(at).value());
    }
    append_register(lines, names, '-', state.small_delete.value());
    if (clipboard)
    {
        append_register(lines, names, '*', state.clipboard.value());
        append_register(lines, names, '+', state.clipboard.value());
    }
    if (state.last_insert != nullptr)
    {
        append_spoken(lines, names, '.', vim_inserted_text(*state.last_insert));
    }
    if (state.last_command_line != nullptr)
    {
        append_spoken(lines, names, ':', *state.last_command_line);
    }
    if (!file_name.empty())
    {
        append_spoken(lines, names, '%', file_name);
    }
    if (state.last_search.has_value())
    {
        append_spoken(lines, names, '/', state.last_search.value().text());
    }
    return lines;
}

std::vector<std::string> vim_jump_lines(const VimJumpList &jumps, const TextBuffer &text)
{
    return position_lines(vim_jumps_cleaned(jumps), text, jump_number_width, jump_lead);
}

std::vector<std::string> vim_change_lines(const VimJumpList &changes, const TextBuffer &text)
{
    return position_lines(changes, text, change_number_width, change_lead);
}

std::string vim_file_information(std::optional<std::string_view> name, bool modified,
                                 const TextBuffer &text, Offset caret)
{
    std::string out = "\"";
    out += name.value_or("[No Name]");
    out += '"';
    if (modified)
    {
        out += " [Modified]";
    }
    if (text.size_bytes() == 0)
    {
        out += " --No lines in buffer--";
        return out;
    }
    const LineNumber line = text.line_containing(caret);
    const std::size_t count = text.line_count();
    out += " line " + std::to_string(line.value) + " of " + std::to_string(count) + " --" +
           std::to_string(line.value * percent / count) + "%-- col ";
    const std::size_t byte = caret.value - text.line_start(line).value + 1;
    const std::size_t column = caret_virtual_column(text, caret).value;
    out += std::to_string(byte);
    if (byte != column)
    {
        out += "-" + std::to_string(column);
    }
    return out;
}

std::string vim_ascii_information(const TextBuffer &text, Offset caret)
{
    const Offset end = text.line_end(text.line_containing(caret));
    if (caret.value >= end.value)
    {
        return "NUL";
    }
    std::string window = text.text_range(
        caret, Offset{caret.value + std::min(end.value - caret.value, character_window)});
    window.resize(whole_code_points(window));
    const std::size_t last = vim_character_end(window, Offset{0}).value;
    const char32_t first = code_point_at(window, Offset{0});
    std::string out;
    std::size_t at = 0;
    if (first < first_multibyte)
    {
        out = "<" + shown_character(first).first + ">  " +
              std::to_string(static_cast<std::uint32_t>(first)) + ",  Hex " +
              radix_text(first, hex_bits, hex_mask, ascii_hex_width) + ",  Octal " +
              radix_text(first, octal_bits, octal_mask, ascii_octal_width);
        at = next_code_point(window, Offset{0}).value;
    }
    while (at < last)
    {
        append_multibyte(out, code_point_at(window, Offset{at}));
        at = next_code_point(window, Offset{at}).value;
    }
    return out;
}
} // namespace nenenib::core
