#include "Retab.hpp"

#include "IndentGuide.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "TextBuffer.hpp"
#include "Utf8.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

namespace nenenib::core
{
namespace
{
// 字下げを読む窓の大きさ。字下げの後ろの字が窓に入るまで、窓を 1 つずつ足して読む（巨大な行でも
// 字下げの分だけを写す）。
constexpr std::size_t indent_read_window = 4096;

[[nodiscard]] constexpr bool retab_blank(char unit) noexcept
{
    return unit == ' ' || unit == '\t';
}

// 桁 from から桁 to までを埋める空白の並び（Vim の ex_retab の num_tabs と num_spaces）。
// expand_tab なら全部空白、そうでなければ次の Tab の止まりまでの Tab・残りの止まりごとの Tab・
// 余りの空白。
[[nodiscard]] std::string rebuilt_run(std::pair<std::size_t, std::size_t> columns, bool expand_tab,
                                      TabStop stop)
{
    const auto [from, to] = columns;
    std::size_t spaces = to - from;
    if (expand_tab)
    {
        return std::string(spaces, ' ');
    }
    std::size_t tabs = 0;
    const std::size_t first_stop = stop.advance(from);
    if (spaces >= first_stop)
    {
        spaces -= first_stop;
        ++tabs;
    }
    tabs += spaces / stop.columns();
    spaces %= stop.columns();
    std::string run(tabs, '\t');
    run.append(spaces, ' ');
    return run;
}

// 空白の並び（line の at から・桁 column から）の終わりのバイトと終わりの桁。
[[nodiscard]] std::pair<std::size_t, std::size_t>
blank_run_end(std::string_view line, std::size_t at, std::size_t column, TabStop stop) noexcept
{
    while (at < line.size() && retab_blank(line[at]))
    {
        column += column_advance(static_cast<unsigned char>(line[at]), column, stop);
        ++at;
    }
    return {at, column};
}

// `!` と expandtab。
using RetabForm = std::pair<bool, bool>;

// 空白の並び run（桁 columns.first から columns.second まで）を Vim
// が置き換えるなら置き換えた並び。 Tab を含む並び（bang なら 2
// つ以上の空白だけの並びも）を作り直し、expandtab か Tab を含む並びなら
// 同じでも置き換え、空白だけの並びは短くなるときだけ置き換える（Vim の ex_retab）。
[[nodiscard]] std::optional<std::string> retabbed_run(std::string_view run,
                                                      std::pair<std::size_t, std::size_t> columns,
                                                      RetabForm form, TabStop stop)
{
    const auto [bang, expand_tab] = form;
    const bool tab = run.contains('\t');
    if (!tab && !(bang && run.size() > 1))
    {
        return std::nullopt;
    }
    std::string rebuilt = rebuilt_run(columns, expand_tab, stop);
    if (!expand_tab && !tab && rebuilt.size() >= run.size())
    {
        return std::nullopt;
    }
    return rebuilt;
}
} // namespace

std::string leading_indent(const TextBuffer &text, LineNumber line)
{
    const std::size_t end = text.line_end(line).value;
    std::size_t at = text.line_start(line).value;
    std::string indent;
    while (at < end)
    {
        const std::size_t stop = std::min(end, at + indent_read_window);
        const std::string piece = text.text_range(Offset{at}, Offset{stop});
        const std::size_t blank = indent_bytes(piece);
        indent.append(piece, 0, blank);
        if (blank < piece.size())
        {
            break;
        }
        at = stop;
    }
    return indent;
}

std::optional<std::string> vim_retabbed_line(std::string_view line, bool bang, bool expand_tab,
                                             RetabStops stops)
{
    std::string out;
    out.reserve(line.size());
    bool replaced = false;
    std::size_t column = 0;
    std::size_t at = 0;
    while (at < line.size())
    {
        if (!retab_blank(line[at]))
        {
            const std::size_t next = next_code_point(line, Offset{at}).value;
            column += column_advance(code_point_at(line, Offset{at}), column, stops.first);
            out.append(line.substr(at, next - at));
            at = next;
            continue;
        }
        const auto [end, end_column] = blank_run_end(line, at, column, stops.first);
        const std::string_view run = line.substr(at, end - at);
        auto rebuilt = retabbed_run(run, std::pair{column, end_column}, RetabForm{bang, expand_tab},
                                    stops.second);
        replaced = replaced || rebuilt.has_value();
        out += rebuilt.has_value() ? std::string_view{rebuilt.value()} : run;
        at = end;
        column = end_column;
    }
    if (!replaced)
    {
        return std::nullopt;
    }
    return out;
}

std::pair<std::size_t, std::size_t> indent_levels(std::string_view indent, std::size_t width)
{
    const std::size_t unit = std::max<std::size_t>(width, 1);
    const auto tabs = static_cast<std::size_t>(std::ranges::count(indent, '\t'));
    const std::size_t spaces = indent.size() - tabs;
    return {tabs + (spaces / unit), spaces % unit};
}

std::string indent_reformed(std::string_view indent, IndentReform reform)
{
    const std::size_t unit = std::max<std::size_t>(reform.shift_columns, 1);
    const auto [levels, rest] = indent_levels(indent, unit);
    switch (reform.form)
    {
    case IndentForm::spaces:
        return std::string((levels * unit) + rest, ' ');
    case IndentForm::tabs:
    {
        std::string reformed(levels, '\t');
        reformed.append(rest, ' ');
        return reformed;
    }
    }
    std::unreachable();
}

namespace
{
// 作り直した字下げのバイト数（作る前に数える）。あふれるなら空（上限を超える側に数える）。
// `:set sw=` の大きな幅で段 × 幅の空白を作ってから断らないため（`>` の shift_fits と同じ形・
// #2231 の 2 回目のレビュー m2）。
[[nodiscard]] std::optional<std::size_t> reformed_size(std::string_view indent,
                                                       IndentReform reform) noexcept
{
    const std::size_t unit = std::max<std::size_t>(reform.shift_columns, 1);
    const auto [levels, rest] = indent_levels(indent, unit);
    switch (reform.form)
    {
    case IndentForm::spaces:
        if (levels > (std::numeric_limits<std::size_t>::max() - rest) / unit)
        {
            return std::nullopt;
        }
        return (levels * unit) + rest;
    case IndentForm::tabs:
        return levels + rest;
    }
    std::unreachable();
}
} // namespace

std::expected<std::vector<VimBlockEdit>, RetabFailure>
indent_reform_edits(const TextBuffer &text, std::pair<LineNumber, LineNumber> lines,
                    IndentReform reform, std::size_t limit)
{
    std::vector<VimBlockEdit> edits;
    std::size_t size = text.size_bytes();
    for (std::size_t line = lines.first.value; line <= lines.second.value; ++line)
    {
        const std::string indent = leading_indent(text, LineNumber{line});
        const auto planned = reformed_size(indent, reform);
        if (!planned.has_value() || planned.value() > limit ||
            size - indent.size() > limit - planned.value())
        {
            return std::unexpected(RetabFailure::too_large);
        }
        std::string reformed = indent_reformed(indent, reform);
        if (reformed == indent)
        {
            continue;
        }
        size = size - indent.size() + reformed.size();
        if (size > limit)
        {
            return std::unexpected(RetabFailure::too_large);
        }
        const Offset start = text.line_start(LineNumber{line});
        edits.push_back(VimBlockEdit{OffsetRange{start, Offset{start.value + indent.size()}},
                                     std::move(reformed)});
    }
    return edits;
}
} // namespace nenenib::core
