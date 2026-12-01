#include "SyntaxLines.hpp"

#include "BracketAnchors.hpp"
#include "BracketDepth.hpp"
#include "BracketDepthMark.hpp"
#include "ColorSpan.hpp"
#include "ComposedSpans.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "GiantLineWindow.hpp"
#include "Lexer.hpp"
#include "LineWalk.hpp"
#include "Utf8.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::application
{
namespace
{
// 錨の行 line で深さを 0 から数え始める（その錨の行に来たとき・ADR 0193 の 2026-12-01 の追補）。
void anchored(std::optional<std::size_t> &depth, std::size_t anchor, std::size_t line) noexcept
{
    if (line == anchor && !depth.has_value())
    {
        depth = 0;
    }
}

// 行 line の行頭で、今の錨と次の錨の数えを始める。
void begin_line(std::optional<BracketAnchors> &brackets, std::size_t line) noexcept
{
    if (brackets.has_value())
    {
        BracketAnchors &anchors = brackets.value();
        anchored(anchors.depth, anchors.anchor, line);
        anchored(anchors.next, anchors.anchor + core::bracket_anchor_step, line);
    }
}

// 1 行ぶん、始めた数えを進める。
void count_line(BracketAnchors &anchors, std::string_view body,
                std::span<const core::ColorSpan> spans) noexcept
{
    if (anchors.depth.has_value())
    {
        anchors.depth = core::bracket_depth_after(body, spans, anchors.depth.value());
    }
    if (anchors.next.has_value())
    {
        anchors.next = core::bracket_depth_after(body, spans, anchors.next.value());
    }
}

// 覚えの数えが錨 anchor の frame に使えるか。錨が覚えの行より後なら歩きの途中で始まり、同じ錨
// なら depth を、次の錨なら（もう始めていれば）next を続ける。
[[nodiscard]] bool anchors_fit(const SyntaxStateCache &cache, std::size_t anchor) noexcept
{
    if (!cache.brackets.has_value())
    {
        return false;
    }
    const BracketAnchors &kept = cache.brackets.value();
    return anchor > cache.line.value || anchor == kept.anchor ||
           (anchor == kept.anchor + core::bracket_anchor_step && kept.next.has_value());
}

// 覚えから続けてよいか（決定 9・追補 #827）。同じ文書を同じ言語で、見えている行の手前から。覚えの
// 行より前の編集は controller が覚えを捨てているので、改訂番号は比べない。括弧を数える歩きは錨の
// 合う覚えからだけ続ける（ADR 0193 の決定 11 と 2026-12-01 の追補）。
[[nodiscard]] bool continues(const SyntaxStateCache &key, const SyntaxStateCache &cache,
                             const std::optional<std::size_t> &anchor) noexcept
{
    return cache.tab == key.tab && cache.language == key.language &&
           cache.line.value <= key.line.value &&
           key.line.value - cache.line.value <= syntax_cache_reach &&
           (!anchor.has_value() || anchors_fit(cache, anchor.value()));
}

// 覚えの数えを錨 anchor の数えへ移す（同じ錨はそのまま・次の錨は next を depth に・錨が覚えの行
// より後なら歩きの途中で始める）。
[[nodiscard]] BracketAnchors moved_anchors(const BracketAnchors &kept, std::size_t anchor) noexcept
{
    if (anchor == kept.anchor)
    {
        return kept;
    }
    if (anchor == kept.anchor + core::bracket_anchor_step)
    {
        return BracketAnchors{anchor, kept.next, std::nullopt};
    }
    return BracketAnchors{anchor, std::nullopt, std::nullopt};
}

// 歩きの始まり（覚えから続けるか、遡りの始まりの行から）。遡りは字句器の遡り（決定 8）と錨の
// 早い方から 1 本で歩く。
[[nodiscard]] SyntaxStateCache started(const SyntaxStateCache &key,
                                       const std::optional<SyntaxStateCache> &cache,
                                       const std::optional<std::size_t> &anchor)
{
    if (cache.has_value() && continues(key, cache.value(), anchor))
    {
        SyntaxStateCache walk = cache.value();
        walk.brackets = anchor.has_value()
                            ? std::optional{moved_anchors(walk.brackets.value_or(BracketAnchors{}),
                                                          anchor.value())}
                            : std::nullopt;
        return walk;
    }
    const bool lexing = core::has_lexer(key.language);
    const std::size_t lexed_start =
        lexing ? key.line.value -
                     std::min(key.line.value - 1, core::syntax_backfill_lines(key.language))
               : key.line.value;
    const std::size_t start = std::min(lexed_start, anchor.value_or(lexed_start));
    // 遡りが文書の 1 行目から始まるかで言語の始まりの状態を決める（#861）。
    return SyntaxStateCache{
        key.tab, key.language, core::LineNumber{start},
        lexing ? core::lex_start_state(key.language, start == 1) : core::LexState{},
        anchor.has_value() ? std::optional{BracketAnchors{anchor.value()}} : std::nullopt};
}

// 遡りの 1 行（walk.line の行を読んで walk.line を 1 進める）。巨大な行は行の全体を写さず、
// 字句の状態を plain に戻して深さはそのまま渡す（ADR 0139 の窓と同じく行を読まない・限界）。
// 括弧を数えないときは区間を作らずに状態だけを進める。
void passed(const core::TextBuffer &text, SyntaxStateCache &walk)
{
    begin_line(walk.brackets, walk.line.value);
    const core::LineNumber line = walk.line;
    ++walk.line.value;
    if (giant_line_index(text, line) != nullptr)
    {
        walk.state = core::LexState{};
        return;
    }
    const std::string body = text.text_range(text.line_start(line), text.line_end(line));
    const bool lexing = core::has_lexer(walk.language);
    if (!walk.brackets.has_value())
    {
        walk.state = core::lex_state(walk.language, walk.state, body);
        return;
    }
    if (!lexing)
    {
        count_line(walk.brackets.value(), body, {});
        return;
    }
    const auto result = core::lex_line(walk.language, walk.state, body);
    walk.state = result.out;
    count_line(walk.brackets.value(), body, result.spans);
}

// 見えている 1 行の括弧の深さ（決定 11・14）。差し込み行は印を付けずに深さだけを進める。
[[nodiscard]] std::optional<std::size_t> bracketed(const std::optional<std::size_t> &depth,
                                                   std::span<const core::ColorSpan> spans,
                                                   LineView &view)
{
    if (!depth.has_value() || view.window.active)
    {
        return depth;
    }
    if (view.composed.has_value())
    {
        return core::bracket_depth_after(view.text, spans, depth.value());
    }
    return core::bracket_depth_marks(view.text, spans, depth.value(), view.bracket_depths);
}
} // namespace

LineWalk line_walk_begin(const core::TextBuffer &text, const SyntaxStateCache &key,
                         std::optional<SyntaxStateCache> &cache, std::size_t &lexed)
{
    const bool lexing = core::has_lexer(key.language);
    const bool brackets = key.brackets.has_value();
    if ((!lexing && !brackets) || key.line.value == 0)
    {
        return LineWalk{};
    }
    const auto anchor =
        brackets ? std::optional{core::bracket_anchor(key.line.value)} : std::nullopt;
    SyntaxStateCache walk = started(key, cache, anchor);
    const std::size_t start = walk.line.value;
    while (walk.line.value < key.line.value)
    {
        passed(text, walk);
    }
    begin_line(walk.brackets, walk.line.value);
    lexed += lexing ? key.line.value - start : 0;
    cache = walk;
    return LineWalk{lexing ? std::optional{walk.state} : std::nullopt,
                    walk.brackets.has_value() ? walk.brackets.value().depth : std::nullopt};
}

core::Language walked_language(const EditorState &state) noexcept
{
    return state.syntax_enabled() ? state.language() : core::Language::plain;
}

LineWalk visible_walk_begin(const EditorState &state, const SyntaxStateCache &where,
                            std::optional<SyntaxStateCache> &cache, std::size_t &lexed)
{
    const bool brackets =
        core::feature_enabled(state.settings(), core::EditorFeature::bracket_colors);
    if (!state.syntax_enabled() && !brackets)
    {
        return LineWalk{};
    }
    const SyntaxStateCache key{where.tab, walked_language(state), where.line, core::LexState{},
                               brackets ? std::optional{BracketAnchors{}} : std::nullopt};
    return line_walk_begin(state.text(), key, cache, lexed);
}

std::optional<core::LexState> syntax_begin(const core::TextBuffer &text,
                                           const SyntaxStateCache &key,
                                           std::optional<SyntaxStateCache> &cache,
                                           std::size_t &lexed)
{
    const SyntaxStateCache lexed_only{key.tab, key.language, key.line, key.state, std::nullopt};
    return line_walk_begin(text, lexed_only, cache, lexed).lex;
}

LineWalk walked_line(core::Language language, const LineWalk &in, LineView &view,
                     std::size_t &lexed)
{
    if (!in.lex.has_value())
    {
        return LineWalk{std::nullopt, bracketed(in.depth, {}, view)};
    }
    ++lexed;
    if (view.window.active)
    {
        return LineWalk{core::LexState{}, in.depth};
    }
    auto result = core::lex_line(language, in.lex.value(), view.text);
    const auto depth = bracketed(in.depth, result.spans, view);
    view.colors = view.composed.has_value()
                      ? composed_spans(result.spans,
                                       composed_source_column(view.display, view.composed.value()),
                                       view.composed.value().inserted_columns)
                      : std::move(result.spans);
    return LineWalk{result.out, depth};
}

std::optional<core::LexState> grid_colored_line(const EditorState &state,
                                                const std::optional<core::LexState> &in,
                                                core::LineNumber line,
                                                std::vector<GridColorRange> &colors)
{
    if (!in.has_value())
    {
        return std::nullopt;
    }
    const auto &text = state.text();
    if (giant_line_index(text, line) != nullptr)
    {
        return core::LexState{};
    }
    const auto start = text.line_start(line);
    const std::string body = text.text_range(start, text.line_end(line));
    auto result = core::lex_line(state.language(), in.value(), body);
    // 区間は昇順なので、桁と位置を 1 回だけ前へ歩いて写す。
    std::size_t byte = 0;
    std::size_t column = 1;
    const auto offset_of = [&byte, &column, &body, start](core::Column wanted)
    {
        for (; column < wanted.value && byte < body.size(); ++column)
        {
            byte = core::next_code_point(body, core::Offset{byte}).value;
        }
        return core::Offset{start.value + byte};
    };
    for (const auto &span : result.spans)
    {
        const auto begin = offset_of(span.begin);
        colors.push_back(GridColorRange{core::OffsetRange{begin, offset_of(span.end)}, span.role});
    }
    return result.out;
}
} // namespace nenenib::application
