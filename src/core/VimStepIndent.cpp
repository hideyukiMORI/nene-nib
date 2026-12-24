#include "VimStepDetail.hpp"

#include "IndentGuide.hpp"
#include "VimIndent.hpp"
#include "VimIndentMarks.hpp"
#include "VimInsertStart.hpp"
#include "VimLineMarks.hpp"
#include "VimMatchingPair.hpp"
#include "VimOperator.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

// INSERT の字下げ（#2194 の段 1）: `Ctrl-t` `Ctrl-d`（Vim の ins_shift → change_indent）と
// 'smartindent'（Vim の open_line の do_si と ins_try_si）。字下げの桁の動かし方は `>` `<` と同じ
// shifted_columns の 1 本、作り直しは vim_indent_text の 1 本（ADR 0196 の決定 4）。
namespace nenenib::core::detail
{
namespace
{
// Vim の 'cinwords' の既定。'smartindent' の行がこの語で始まれば次の行を 1 段深くする。
constexpr std::array<std::string_view, 6> cinwords{"if", "else", "while", "do", "for", "switch"};
// 語の後ろを見るのに読むバイト数（いちばん長い語 + 1）。
constexpr std::size_t cinword_window = 7;
// 'iskeyword' の既定 `@,48-57,_,192-255` の 192（UTF-8 の先頭のバイトは語の字に数える）。
constexpr unsigned char first_word_high_byte = 192;
constexpr char32_t zero_key = U'0';
constexpr char32_t caret_key = U'^';

[[nodiscard]] constexpr bool is_blank(char unit) noexcept
{
    return unit == ' ' || unit == '\t';
}

// Vim の vim_iswordc を 1 バイトに当てた形（'iskeyword' の既定）。
[[nodiscard]] constexpr bool is_word_byte(char unit) noexcept
{
    const auto byte = static_cast<unsigned char>(unit);
    return (byte >= '0' && byte <= '9') || (byte >= 'a' && byte <= 'z') ||
           (byte >= 'A' && byte <= 'Z') || byte == '_' || byte >= first_word_high_byte;
}

[[nodiscard]] char byte_at(const TextBuffer &text, Offset at)
{
    const std::string unit = text.text_range(at, Offset{at.value + single_step});
    return unit.empty() ? '\0' : unit.front();
}

// 行 line の字下げの桁（Vim の get_indent）。字下げの分だけ読む。
[[nodiscard]] std::size_t line_indent(const TextBuffer &text, LineNumber line)
{
    const Offset start = text.line_start(line);
    const std::size_t blanks = leading_blank_bytes(text, start, text.line_end(line));
    return indent_cells(text.text_range(start, Offset{start.value + blanks}), text.tab_stop());
}

// [from, limit) が 'cinwords' の語で始まるか（Vim の cin_is_cinword・頭の空白は飛ばす）。
[[nodiscard]] bool starts_with_cinword(const TextBuffer &text, Offset from, Offset limit)
{
    const Offset head{from.value + leading_blank_bytes(text, from, limit)};
    const std::string word =
        text.text_range(head, Offset{std::min(limit.value, head.value + cinword_window)});
    for (const std::string_view candidate : cinwords)
    {
        if (std::string_view{word}.starts_with(candidate) &&
            (word.size() == candidate.size() || !is_word_byte(word[candidate.size()])))
        {
            return true;
        }
    }
    return false;
}

// 'smartindent' が新しい行の字下げを読む行の範囲と、今の桁（open_line の ptr と newindent）。
using IndentSource = std::pair<OffsetRange, std::size_t>;

// 下へ開く行の `#` の行を上へ飛ばす（open_line の FORWARD の Skip preprocessor directives）。
// 行頭が `#` の行のあいだ上がり、着いた行の全体と字下げ。1 行目の `#` の行ならそこで止まる。
[[nodiscard]] IndentSource preprocessor_skipped_up(const TextBuffer &text, LineNumber line)
{
    while (line.value > 1 && byte_at(text, text.line_start(line)) == '#')
    {
        line = LineNumber{line.value - 1};
    }
    return {OffsetRange{text.line_start(line), text.line_end(line)}, line_indent(text, line)};
}

// [from, p] の p から後ろへ空白を飛ばした位置（Vim の `while (p > ptr && VIM_ISWHITE(*p)) --p`）。
[[nodiscard]] Offset blank_skipped_back(const TextBuffer &text, Offset from, Offset p)
{
    const std::size_t blanks = trailing_blank_bytes(text, from, Offset{p.value + single_step});
    return Offset{p.value + single_step - blanks > from.value ? p.value - blanks : from.value};
}

// 下へ開く行の 'smartindent'（open_line の FORWARD の Not a comment line）。source は読む行の範囲と
// 今の桁で、答えは桁と、1 段深くするか・`{` の行か（no_si）。
using ForwardIndent = std::tuple<std::size_t, bool, bool>;
[[nodiscard]] ForwardIndent forward_smart_indent(const TextBuffer &text, IndentSource source)
{
    auto [range, columns] = source;
    const std::size_t tail = trailing_blank_bytes(text, range.begin, range.end);
    if (range.end.value - tail == range.begin.value)
    {
        return {columns, false, false};
    }
    const Offset last{range.end.value - tail - single_step};
    const char last_char = byte_at(text, last);
    Offset p = last;
    if (last_char == '{' || last_char == ';')
    {
        p = p.value > range.begin.value ? Offset{p.value - single_step} : p;
        p = blank_skipped_back(text, range.begin, p);
    }
    // 複数の行にまたがる条件（`if (a &&` の次の行の `b) {`）は `(` の行に揃える。
    if (byte_at(text, p) == ')')
    {
        const auto open = unmatched_open_before(text, p, '(');
        if (open.has_value())
        {
            const LineNumber line = line_of(text, open.value());
            columns = line_indent(text, line);
            range = OffsetRange{text.line_start(line), text.line_end(line)};
        }
    }
    if (last_char == '{')
    {
        return {columns, true, true};
    }
    const bool cinword =
        last_char != ';' && last_char != '}' && starts_with_cinword(text, range.begin, range.end);
    return {columns, cinword, false};
}

// 'smartindent' が開いた行の答え: 桁・1 段深くするか・印 indented・印 can_back（VimIndentMarks）。
using SmartOpening = std::tuple<std::size_t, bool, bool, bool>;

// 下へ開く行（open_line の FORWARD）。行頭が `#` なら上の `#` でない行から読む。
[[nodiscard]] SmartOpening forward_opened(const TextBuffer &text, LineNumber line,
                                          OffsetRange range, std::size_t columns)
{
    IndentSource source{range, columns};
    if (byte_at(text, range.begin) == '#')
    {
        source = preprocessor_skipped_up(text, line);
    }
    const auto [found, indented, brace] = forward_smart_indent(text, source);
    return {found, indented, indented && !brace, false};
}

// 上へ開く行の 'smartindent'（open_line の BACKWARD）。`#` の行は下へ飛ばし（行末の `\` で続く
// 行も）、続きのまま本文の終わりに着いたら桁は 0。着いた行が `}` で始まれば 1 段深く、ほかは
// `{` が前の行の字下げまで戻せる印。
[[nodiscard]] SmartOpening backward_smart_indent(const TextBuffer &text, LineNumber line,
                                                 std::size_t columns)
{
    if (byte_at(text, text.line_start(line)) == '#')
    {
        bool continued = false;
        while ((byte_at(text, text.line_start(line)) == '#' || continued) &&
               line.value < text.line_count())
        {
            const Offset end = text.line_end(line);
            continued = end.value > text.line_start(line).value &&
                        byte_at(text, Offset{end.value - single_step}) == '\\';
            line = LineNumber{line.value + 1};
        }
        columns = continued ? 0 : line_indent(text, line);
    }
    const Offset start = text.line_start(line);
    const Offset first{start.value + leading_blank_bytes(text, start, text.line_end(line))};
    const bool closing = byte_at(text, first) == '}';
    return {columns, closing, closing, !closing};
}

// 1 段深くした桁（open_line の did_si: 'shiftround' なら先に shiftwidth の倍数へ切り下げる）。
[[nodiscard]] std::size_t deepened(std::size_t columns, const VimIndent &indent)
{
    const std::size_t width = vim_shift_columns(indent);
    const std::size_t base = indent.shift_round ? columns - columns % width : columns;
    return base + width;
}

// 字下げを columns 桁に作り直して文字 code を打った置き換え（Vim の ins_try_si の set_indent と
// shift_line の後の insertchar）。set_indent はキャレットを新しい字下げの後ろに置く。
[[nodiscard]] VimStep reindented_typed(const VimState &state, const VimEditorView &view,
                                       std::size_t columns, char code)
{
    const TextBuffer &text = view.text;
    const LineNumber line = line_of(text, view.selection.caret);
    const Offset start = text.line_start(line);
    const std::size_t blanks = leading_blank_bytes(text, start, text.line_end(line));
    std::string body = vim_indent_text(columns, view.indent);
    body.push_back(code);
    const Offset rest{start.value + body.size()};
    return VimStep{state, VimReplaceRange{OffsetRange{start, Offset{start.value + blanks}},
                                          std::move(body), rest, EditBoundary::absorb,
                                          VimLineMarks::kept}};
}

// 1 段浅くした桁（ins_try_si の shift_line(TRUE, FALSE, 1)・'shiftround' に依らず丸めない）。
[[nodiscard]] std::size_t shallower(std::size_t columns, const VimIndent &indent)
{
    VimIndent plain = indent;
    plain.shift_round = false;
    return shifted_columns(columns, ShiftBy{VimOperator::shift_left, single_step}, plain)
        .value_or(0);
}

// `}` の桁（ins_try_si）。対になる `{` の行の字下げで、`{` の手前（空白を飛ばす）が `)` ならその
// `(` の行の字下げ。対が無ければ 1 段浅く、行頭なら何もしない（値なし）。
[[nodiscard]] std::optional<std::size_t> closing_columns(const TextBuffer &text, Offset caret,
                                                         const VimIndent &indent)
{
    const LineNumber line = line_of(text, caret);
    const auto open = unmatched_open_before(text, caret, '{');
    if (!open.has_value())
    {
        if (caret == text.line_start(line))
        {
            return std::nullopt;
        }
        return shallower(line_indent(text, line), indent);
    }
    // Vim の `if (i > 0) while (--i > 0 && VIM_ISWHITE(ptr[i]));`。
    const Offset start = text.line_start(line_of(text, open.value()));
    Offset before = open.value();
    if (before.value > start.value)
    {
        do
        {
            before = Offset{before.value - single_step};
        } while (before.value > start.value && is_blank(byte_at(text, before)));
    }
    Offset anchor = open.value();
    if (byte_at(text, before) == ')')
    {
        anchor = unmatched_open_before(text, before, '(').value_or(open.value());
    }
    return line_indent(text, line_of(text, anchor));
}

// `O` の行の `{` が戻すか（ins_try_si の can_si_back）。空と `#` の行を飛ばした上の行の字下げが今の
// 行の字下げ以上なら戻さない。
[[nodiscard]] bool back_brace_shifts(const TextBuffer &text, LineNumber line)
{
    const std::size_t current = line_indent(text, line);
    LineNumber above = line;
    while (above.value > 1)
    {
        above = LineNumber{above.value - 1};
        const Offset start = text.line_start(above);
        const Offset end = text.line_end(above);
        const Offset first{start.value + leading_blank_bytes(text, start, end)};
        if (first != end && byte_at(text, first) != '#')
        {
            break;
        }
    }
    return line_indent(text, above) < current;
}
} // namespace

bool opens_indented(const VimEditorView &view) noexcept
{
    return view.autoindent || view.indent.smart_indent;
}

VimIndentMarks opened_marks(const VimEditorView &view) noexcept
{
    return VimIndentMarks{view.indent.smart_indent, false, false, 0, 0};
}

OpenedIndent opened_indent(const VimState &state, const VimEditorView &view, bool splits,
                           bool below)
{
    const TextBuffer &text = view.text;
    const LineNumber line = line_of(text, view.selection.caret);
    const Offset start = text.line_start(line);
    const Offset end = text.line_end(line);
    const Offset limit = splits ? view.selection.caret : end;
    const std::size_t blanks = leading_blank_bytes(text, start, limit);
    std::size_t columns =
        indent_cells(text.text_range(start, Offset{start.value + blanks}), text.tab_stop());
    if (columns == 0)
    {
        columns = state.indent_marks.second_line;
    }
    const bool smart = view.indent.smart_indent;
    VimIndentMarks marks = opened_marks(view);
    // 字下げだけの行の改行（trunc_line）・空の行・`{` の前で割る改行は 'smartindent' を見ない。
    const bool truncated = below && state.auto_indented;
    const Offset after{limit.value + leading_blank_bytes(text, limit, end)};
    const bool before_brace = splits && byte_at(text, after) == '{';
    if (!smart || truncated || limit == start || before_brace)
    {
        return {vim_indent_text(columns, view.indent), marks};
    }
    const auto [found, deeper, indented, back] =
        below ? forward_opened(text, line, OffsetRange{start, limit}, columns)
              : backward_smart_indent(text, line, columns);
    marks.indented = indented;
    marks.can_back = back;
    return {vim_indent_text(deeper ? deepened(found, view.indent) : found, view.indent), marks};
}

namespace
{
// キャレットの手前が空白と Tab だけか（Vim の inindent(0)）。
[[nodiscard]] bool caret_in_indent_area(const VimEditorView &view)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const Offset start = text.line_start(line_of(text, caret));
    return start.value + leading_blank_bytes(text, start, caret) == caret.value;
}

// 打った `}`（ins_try_si の can_si）。
[[nodiscard]] std::optional<VimStep> closing_typed(const VimState &state, const VimEditorView &view)
{
    if (!state.indent_marks.can_adjust || !caret_in_indent_area(view))
    {
        return std::nullopt;
    }
    return closing_columns(view.text, view.selection.caret, view.indent)
        .transform([&](std::size_t columns)
                   { return reindented_typed(state, view, columns, '}'); });
}

// 打った `{`（ins_try_si の did_si と can_si_back）。行頭では戻さない。
[[nodiscard]] std::optional<VimStep> opening_typed(const VimState &state, const VimEditorView &view)
{
    const VimIndentMarks &marks = state.indent_marks;
    const TextBuffer &text = view.text;
    const LineNumber line = line_of(text, view.selection.caret);
    if ((!marks.indented && !marks.can_back) || view.selection.caret == text.line_start(line))
    {
        return std::nullopt;
    }
    if (marks.can_back && line.value > 1 && !back_brace_shifts(text, line))
    {
        return std::nullopt;
    }
    return reindented_typed(state, view, shallower(line_indent(text, line), view.indent), '{');
}

// 打った `#`（ins_try_si の set indent of '#' always to 0）。今の桁を次の改行のために覚える。
[[nodiscard]] std::optional<VimStep> hash_typed(const VimState &state, const VimEditorView &view)
{
    const TextBuffer &text = view.text;
    const LineNumber line = line_of(text, view.selection.caret);
    if (!state.indent_marks.can_adjust || !caret_in_indent_area(view) ||
        view.selection.caret == text.line_start(line))
    {
        return std::nullopt;
    }
    VimState next = state;
    next.indent_marks.second_line = line_indent(text, line);
    return reindented_typed(next, view, 0, '#');
}
} // namespace

std::optional<VimStep> smart_indented_character(const VimState &state, const VimEditorView &view,
                                                VimCharacter key)
{
    if (!view.indent.smart_indent)
    {
        return std::nullopt;
    }
    if (key.code == U'}')
    {
        return closing_typed(state, view);
    }
    if (key.code == U'{')
    {
        return opening_typed(state, view);
    }
    return key.code == U'#' ? hash_typed(state, view) : std::nullopt;
}

namespace
{
// `Ctrl-t` `Ctrl-d` の前の行の姿: 置き換える範囲・字下げの文字列（`0 Ctrl-d` は打った `0` を除いた
// 後の行の字下げ）・字下げの後ろから置き換えの終わりまでの本文・キャレットの行頭からのバイト。
using ShiftSource = std::tuple<OffsetRange, std::string, std::string, std::size_t>;

// 置き換えの範囲と字下げ（ins_shift の del_char の後の行を change_indent が見る形）。zeroing なら
// キャレットの手前の `0` か `^` を除く。除いた所が字下げの終わりなら、後ろの空白も字下げに数える。
[[nodiscard]] ShiftSource shift_source(const TextBuffer &text, Offset caret, bool zeroing)
{
    const LineNumber line = line_of(text, caret);
    const Offset start = text.line_start(line);
    const Offset end = text.line_end(line);
    const std::size_t blanks = leading_blank_bytes(text, start, end);
    const Offset indent_end{start.value + blanks};
    std::string indent = text.text_range(start, indent_end);
    if (!zeroing)
    {
        return {OffsetRange{start, indent_end}, std::move(indent), std::string{},
                caret.value - start.value};
    }
    const Offset cut{caret.value - single_step};
    if (cut == indent_end)
    {
        const std::size_t more = leading_blank_bytes(text, caret, end);
        indent += text.text_range(caret, Offset{caret.value + more});
        return {OffsetRange{start, Offset{caret.value + more}}, std::move(indent), std::string{},
                cut.value - start.value};
    }
    return {OffsetRange{start, caret}, std::move(indent), text.text_range(indent_end, cut),
            cut.value - start.value};
}

// 字下げの中のキャレットの行き先（change_indent の Compute the screen column）。字下げの頭から
// 1 文字ずつ桁を数え、target 桁を含む文字の頭で止まる。その頭が target より左なら空白を足して
// target に揃える（足した字下げと、行頭からのバイト）。
using IndentCaret = std::pair<std::string, std::size_t>;
[[nodiscard]] IndentCaret caret_in_indent(std::string indent, std::size_t target, TabStop stop)
{
    std::size_t column = 0;
    std::size_t at = 0;
    std::size_t start_column = 0;
    while (at < indent.size())
    {
        const std::size_t width = indent[at] == '\t' ? stop.advance(column) : single_step;
        if (column + width > target)
        {
            break;
        }
        column += width;
        ++at;
    }
    start_column = column;
    if (at < indent.size() && start_column != target)
    {
        indent.insert(at, target - start_column, ' ');
        at += target - start_column;
    }
    return {std::move(indent), at};
}

// INSERT を始めた位置を字下げの変化に合わせる（change_indent の May have to adjust the start of the
// insert）。キャレットが字下げに触れていた・中だったら行頭へ、ほかは字下げのバイトの差だけ動かす。
using IndentBytes = std::pair<std::size_t, std::size_t>;
[[nodiscard]] std::optional<VimInsertStart> shifted_start(std::optional<VimInsertStart> start,
                                                          LineNumber line, bool touching,
                                                          IndentBytes bytes)
{
    const auto [old_bytes, new_bytes] = bytes;
    if (!start.has_value() || start.value().line != line || start.value().byte_column == 0)
    {
        return start;
    }
    VimInsertStart moved = start.value();
    if (touching || moved.byte_column + new_bytes <= old_bytes)
    {
        moved.byte_column = 0;
        return moved;
    }
    moved.byte_column = moved.byte_column + new_bytes - old_bytes;
    return moved;
}
} // namespace

namespace
{
// `0 Ctrl-d` `^ Ctrl-d` か（ins_shift の `lastc == '0' || lastc == '^'` と `col >
// 0`）。直前に打った 文字がキャレットの手前にあるときだけ。
[[nodiscard]] bool zeroes_indent(const VimState &state, const VimEditorView &view,
                                 VimSpecialKey key)
{
    const char32_t last = state.indent_marks.last_typed;
    const Offset caret = view.selection.caret;
    const TextBuffer &text = view.text;
    if (key != VimSpecialKey::control_d || (last != zero_key && last != caret_key) ||
        caret == text.line_start(line_of(text, caret)))
    {
        return false;
    }
    return byte_at(text, Offset{caret.value - single_step}) == static_cast<char>(last);
}

// 新しい字下げの桁（`Ctrl-t` `Ctrl-d` は 'shiftround' に依らず丸める・ins_shift の change_indent の
// round）。`0 Ctrl-d` は 0。大きすぎる桁と、文書が上限を超える字下げは値なし（#1341）。
[[nodiscard]] std::optional<std::size_t>
shifted_target(const VimEditorView &view, VimSpecialKey key, std::size_t columns, std::size_t bytes)
{
    VimIndent rounded = view.indent;
    rounded.shift_round = true;
    const ShiftBy shift{key == VimSpecialKey::control_t ? VimOperator::shift_right
                                                        : VimOperator::shift_left,
                        single_step};
    const auto moved = shifted_columns(columns, shift, rounded);
    const std::size_t size = view.text.size_bytes();
    const std::size_t room = view.document_limit > size ? view.document_limit - size : 0;
    if (!moved.has_value() || vim_indent_size(moved.value(), view.indent) > bytes + room)
    {
        return std::nullopt;
    }
    return moved;
}

// 作り直した字下げと、置き換えの頭からのキャレットのバイト（change_indent の Try to put cursor on
// same character）。キャレットが字下げの後ろなら最初の非空白からの距離を保ち、字下げの中なら最初の
// 非空白から左への桁の距離を保つ（caret_in_indent）。
[[nodiscard]] IndentCaret placed_indent(const ShiftSource &source, std::size_t moved,
                                        const VimIndent &indent)
{
    const auto &[range, old_indent, middle, column] = source;
    std::string fresh = vim_indent_text(moved, indent);
    if (column >= old_indent.size())
    {
        const std::size_t landing = fresh.size() + (column - old_indent.size());
        return {std::move(fresh), landing};
    }
    const std::size_t columns = indent_cells(old_indent, indent.tab_stop);
    const std::size_t distance =
        columns - indent_cells(old_indent.substr(0, column), indent.tab_stop);
    return caret_in_indent(std::move(fresh), moved > distance ? moved - distance : 0,
                           indent.tab_stop);
}
} // namespace

VimStep insert_shifted(const VimState &state, const VimEditorView &view, VimSpecialKey key)
{
    const TextBuffer &text = view.text;
    const Offset caret = view.selection.caret;
    const LineNumber line = line_of(text, caret);
    const Offset start = text.line_start(line);
    const bool zeroing = zeroes_indent(state, view, key);
    const ShiftSource source = shift_source(text, caret, zeroing);
    const auto &[range, indent, middle, column] = source;
    const std::size_t columns = indent_cells(indent, text.tab_stop());
    const auto moved =
        zeroing ? std::optional<std::size_t>{0} : shifted_target(view, key, columns, indent.size());
    if (!moved.has_value())
    {
        return VimStep{state, VimNoEffect{}};
    }
    auto [fresh, landing] = placed_indent(source, moved.value(), view.indent);
    VimState next = state;
    if (zeroing && state.indent_marks.last_typed == caret_key)
    {
        next.indent_marks.second_line = columns;
    }
    next.insert_start = shifted_start(state.insert_start, line, column <= indent.size(),
                                      IndentBytes{indent.size(), fresh.size()});
    const Offset end = text.line_end(line);
    next.auto_indented = state.auto_indented && middle.empty() &&
                         leading_blank_bytes(text, range.end, end) == end.value - range.end.value;
    std::string body = fresh + middle;
    if (body == text.text_range(range.begin, range.end) && start.value + landing == caret.value)
    {
        return VimStep{std::move(next), VimNoEffect{}};
    }
    return VimStep{std::move(next),
                   VimReplaceRange{range, std::move(body), Offset{start.value + landing},
                                   EditBoundary::absorb, VimLineMarks::kept}};
}
} // namespace nenenib::core::detail
