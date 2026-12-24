// Vim の `:[range]ce[nter] [width]` `:[range]ri[ght] [width]` `:[range]le[ft] [indent]` と、`:g` の
// 中の同じ命令（#2320・#2193 の段 3・Vim の ex_align）。作り直すのは行の字下げだけで、変わった行の
// 字下げの区間の編集の列を 1 回の効果（undo 1 単位）で写す（`:retab` と同じ形）。桁は
// column_advance（display_width の表）の 1 本で数え、字下げは `>` `<` と同じ vim_indent_text
// （'expandtab' と文書の 'tabstop' に従う）で作る。
#include "VimStepDetail.hpp"

#include "Column.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "LineNumber.hpp"
#include "TextPosition.hpp"
#include "Utf8.hpp"
#include "VimCaret.hpp"
#include "VimIndent.hpp"
#include "VimMarkPosition.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
using detail::ex_landing_column;
using detail::ex_rested;

// 幅と字下げの桁の上限。Vim の int より大きい値は数えても同じ答えにならないので、ここで止める
// （文書の上限を超える字下げは後で too_large になる）。
constexpr std::size_t column_limit = std::size_t{1} << 31U;

[[nodiscard]] bool is_white(char letter) noexcept
{
    return letter == ' ' || letter == '\t';
}

// 行の頭の空白と Tab のバイト数（Vim の skipwhite）。
[[nodiscard]] std::size_t indent_bytes(std::string_view line) noexcept
{
    std::size_t end = 0;
    while (end < line.size() && is_white(line[end]))
    {
        ++end;
    }
    return end;
}

// 末尾の空白と Tab を除いた本文（Vim の linelen が数える所）。
[[nodiscard]] std::string_view without_trailing_white(std::string_view text) noexcept
{
    std::size_t end = text.size();
    while (end > 0 && is_white(text[end - 1]))
    {
        --end;
    }
    return text.substr(0, end);
}

// column 桁（0 始まり）から置いた text の終わりの桁。
[[nodiscard]] std::size_t width_from(std::string_view text, std::size_t column,
                                     TabStop stop) noexcept
{
    for (std::size_t at = 0; at < text.size(); at = next_code_point(text, Offset{at}).value)
    {
        column += column_advance(code_point_at(text, Offset{at}), column, stop);
    }
    return column;
}

// `:ri` の本文に Tab があるときの字下げ（Vim の ex_align: 幅に収まるまで減らし、収まったら幅を
// 超えない所まで増やす）。body は字下げの後ろの本文（末尾の空白を除いた）。
[[nodiscard]] std::int64_t tab_fitted(std::string_view body, std::int64_t indent, std::size_t width,
                                      TabStop stop)
{
    while (indent > 0 && width_from(body, static_cast<std::size_t>(indent), stop) > width)
    {
        --indent;
    }
    if (indent <= 0)
    {
        return indent;
    }
    while (width_from(body, static_cast<std::size_t>(indent) + 1, stop) <= width)
    {
        ++indent;
    }
    return indent;
}

// 行の新しい字下げの桁（Vim の ex_align）。`:ce` `:ri` は空の行と空白だけの行を飛ばす（値なし）。
[[nodiscard]] std::optional<std::size_t> aligned_indent(std::string_view line,
                                                        const ExLinesRequest &request, TabStop stop)
{
    const std::size_t width = std::min(request.columns, column_limit);
    const ExLineVerb verb = request.verb;
    if (verb == ExLineVerb::left_lines)
    {
        return width;
    }
    const std::size_t start = indent_bytes(line);
    const std::string_view body = without_trailing_white(line.substr(start));
    if (body.empty())
    {
        return std::nullopt;
    }
    const std::size_t indent = width_from(line.substr(0, start), 0, stop);
    const auto length = static_cast<std::int64_t>(width_from(body, indent, stop) - indent);
    const auto wide = static_cast<std::int64_t>(width);
    std::int64_t wanted = verb == ExLineVerb::center_lines ? (wide - length) / 2 : wide - length;
    if (verb == ExLineVerb::right_lines && body.find('\t') != std::string_view::npos)
    {
        wanted = tab_fitted(body, wanted, width, stop);
    }
    return static_cast<std::size_t>(std::max<std::int64_t>(wanted, 0));
}

// 揃えた行の本文（揃えない行は値なし）。
[[nodiscard]] std::optional<std::string>
aligned_line(std::string_view line, const ExLinesRequest &request, const VimIndent &indent)
{
    const auto columns = aligned_indent(line, request, indent.tab_stop);
    if (!columns.has_value())
    {
        return std::nullopt;
    }
    return vim_indent_text(columns.value(), indent) + std::string{line.substr(indent_bytes(line))};
}

// 揃えの答え: 変わった行の字下げの編集の列（上から）と、本文が変わった最初の行。
using AlignPass = std::pair<std::vector<VimBlockEdit>, std::optional<std::size_t>>;

// lines（上から）を揃える。揃えた後の文書が上限を超えるなら値なし。
[[nodiscard]] std::optional<AlignPass> align_pass(const VimEditorView &view,
                                                  const ExLinesRequest &request,
                                                  std::span<const std::size_t> lines)
{
    const TextBuffer &text = view.text;
    std::size_t size = text.size_bytes();
    AlignPass pass;
    for (const std::size_t line : lines)
    {
        const std::string before = text.line_text(LineNumber{line});
        const auto columns = aligned_indent(before, request, text.tab_stop());
        if (!columns.has_value())
        {
            continue;
        }
        const std::size_t old_indent = indent_bytes(before);
        const std::size_t new_indent = vim_indent_size(columns.value(), view.indent);
        if (new_indent > old_indent && new_indent - old_indent > view.document_limit - size)
        {
            return std::nullopt;
        }
        std::string made = vim_indent_text(columns.value(), view.indent);
        if (std::string_view{before}.substr(0, old_indent) == made)
        {
            continue;
        }
        size = size + new_indent - old_indent;
        const Offset start = text.line_start(LineNumber{line});
        pass.first.push_back(
            VimBlockEdit{OffsetRange{start, Offset{start.value + old_indent}}, std::move(made)});
        pass.second = pass.second.value_or(line);
    }
    return pass;
}

// 揃えた後のキャレット（line の行の最初の非空白・Vim の ex_align の beginline(BL_WHITE |
// BL_FIX)）。 位置は編集の後の本文の座標。 after
// は揃えた後の行（揃えない行・変わらない行は値なし）。
[[nodiscard]] Offset aligned_caret(const VimEditorView &view, std::span<const VimBlockEdit> edits,
                                   std::size_t line, const std::optional<std::string> &after)
{
    const TextBuffer &text = view.text;
    const std::size_t original = text.line_start(LineNumber{line}).value;
    std::size_t start = original;
    for (const VimBlockEdit &edit : edits)
    {
        if (edit.range.begin.value >= original)
        {
            break;
        }
        start = start + edit.utf8.size() - (edit.range.end.value - edit.range.begin.value);
    }
    return Offset{start + ex_landing_column(after.value_or(text.line_text(LineNumber{line})))};
}

// 範囲の `u` の戻り先（Vim の u_undoredo・塊は u_save(first - 1, last + 1) の 1
// つ）。覚えたカーソル の行が塊の前後 1
// 行までならそこ、無ければ本当に変わった最初の行（無ければ最初の行）の最初の
// 非空白（beginline(BL_SOL | BL_FIX)）。
[[nodiscard]] Offset aligned_restore(const VimEditorView &view, detail::ExLineSpan span,
                                     std::optional<std::size_t> changed)
{
    const TextBuffer &text = view.text;
    const std::size_t caret = text.line_containing(view.selection.caret).value;
    if (caret + 1 >= span.first && caret <= span.second + 1)
    {
        return view.selection.caret;
    }
    return vim_first_non_blank(text, text.line_start(LineNumber{changed.value_or(span.first)}));
}

[[nodiscard]] VimStep too_large(const VimState &state)
{
    return detail::failed(VimStep{ex_rested(state), VimNoEffect{}}, VimRepeatFailure::too_large);
}

// 揃えた 1 歩。本文に触れなくても Vim は変更に数える（u_save と changed_lines・空の単位・ADR 0181
// の決定 3）。last_change は Vim が最後に changed_lines に渡した行の桁 0。
[[nodiscard]] VimStep aligned_step(const VimState &state, std::vector<VimBlockEdit> edits,
                                   Offset caret, std::size_t last_change)
{
    if (edits.empty())
    {
        return VimStep{ex_rested(state), VimMoveTo{caret}};
    }
    return VimStep{ex_rested(state), VimReplaceBlock{std::move(edits), caret,
                                                     VimMarkPosition{LineNumber{last_change}, 0}}};
}
} // namespace

namespace detail
{
VimStep ex_aligned(const VimState &state, const VimEditorView &view, const ExLinesRequest &request,
                   ExLineSpan span)
{
    std::vector<std::size_t> lines;
    lines.reserve(span.second - span.first + 1);
    for (std::size_t line = span.first; line <= span.second; ++line)
    {
        lines.push_back(line);
    }
    auto pass = align_pass(view, request, lines);
    if (!pass.has_value())
    {
        return too_large(state);
    }
    const std::size_t line = view.text.line_containing(view.selection.caret).value;
    const Offset caret = aligned_caret(
        view, pass.value().first, line,
        line >= span.first && line <= span.second
            ? aligned_line(view.text.line_text(LineNumber{line}), request, view.indent)
            : std::nullopt);
    const Offset restore = aligned_restore(view, span, pass.value().second);
    VimStep step = aligned_step(state, std::move(pass.value().first), caret, span.first);
    step.restore = restore;
    step.change =
        VimChangeMark{VimChange::changed, TextPosition{LineNumber{span.first}, Column{1}}};
    return step;
}

VimStep global_aligned(const VimState &state, const VimEditorView &view,
                       const ExLinesRequest &request, std::span<const std::size_t> marked)
{
    auto pass = align_pass(view, request, marked);
    if (!pass.has_value())
    {
        return too_large(state);
    }
    const Offset caret = aligned_caret(
        view, pass.value().first, marked.back(),
        aligned_line(view.text.line_text(LineNumber{marked.back()}), request, view.indent));
    VimStep step = aligned_step(state, std::move(pass.value().first), caret, marked.back());
    // `:g` は当たった行のキャレットを桁 0 に置いてから命令を流すので、u の戻り先は最初の行の頭。
    step.restore = view.text.line_start(LineNumber{marked.front()});
    step.change = VimChangeMark{VimChange::changed, std::nullopt};
    return context_marked(std::move(step), view);
}
} // namespace detail
} // namespace nenenib::core
