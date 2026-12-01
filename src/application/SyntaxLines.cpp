#include "SyntaxLines.hpp"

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
#include <utility>
#include <vector>

namespace nenenib::application
{
namespace
{
// 覚えから続けてよいか（決定 9・追補 #827）。同じ文書を同じ言語で、見えている行の手前から。覚えの
// 行より前の編集は controller が覚えを捨てているので、改訂番号は比べない。括弧を数える歩きは深さを
// 持つ覚えからだけ続ける（ADR 0193 の決定 11）。
[[nodiscard]] bool continues(const SyntaxStateCache &key, const SyntaxStateCache &cache,
                             bool brackets) noexcept
{
    return cache.tab == key.tab && cache.language == key.language &&
           cache.line.value <= key.line.value &&
           key.line.value - cache.line.value <= syntax_cache_reach &&
           (!brackets || cache.depth.has_value());
}

// 遡りの行数（決定 8・ADR 0193 の決定 11）。
[[nodiscard]] std::size_t backfill_lines(core::Language language, bool brackets) noexcept
{
    const std::size_t lexed = core::has_lexer(language) ? core::syntax_backfill_lines(language) : 0;
    return brackets ? std::max(lexed, core::bracket_backfill_lines) : lexed;
}

// 遡りの 1 行。巨大な行は行の全体を写さず、字句の状態を plain に戻して深さはそのまま渡す（ADR 0139
// の窓と同じく行を読まない・限界）。括弧を数えないときは区間を作らずに状態だけを進める。
[[nodiscard]] LineWalk passed(const core::TextBuffer &text, core::Language language,
                              const LineWalk &in, core::LineNumber line)
{
    if (giant_line_index(text, line) != nullptr)
    {
        return LineWalk{in.lex.has_value() ? std::optional{core::LexState{}} : std::nullopt,
                        in.depth};
    }
    const std::string body = text.text_range(text.line_start(line), text.line_end(line));
    if (!in.depth.has_value())
    {
        return LineWalk{core::lex_state(language, in.lex.value_or(core::LexState{}), body),
                        std::nullopt};
    }
    if (!in.lex.has_value())
    {
        return LineWalk{std::nullopt, core::bracket_depth_after(body, {}, in.depth.value())};
    }
    const auto result = core::lex_line(language, in.lex.value(), body);
    return LineWalk{result.out, core::bracket_depth_after(body, result.spans, in.depth.value())};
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
// 覚えが無いときの遡りの始まりの行（決定 8・ADR 0193 の決定 11）。
[[nodiscard]] std::size_t backfill_start(const SyntaxStateCache &key, bool brackets) noexcept
{
    return key.line.value - std::min(key.line.value - 1, backfill_lines(key.language, brackets));
}

// 覚えから続ける歩きの始まり。括弧を数えるときは覚えが深さを持つ（continues が確かめた）。
[[nodiscard]] LineWalk kept_walk(const SyntaxStateCache &cache, bool lexing, bool brackets)
{
    return LineWalk{lexing ? std::optional{cache.state} : std::nullopt,
                    brackets ? std::optional{cache.depth.value_or(0)} : std::nullopt};
}

// 覚えが無いときの歩きの始まり。遡りが文書の 1 行目から始まるかで言語の始まりの状態を決める
// （#861）。深さは 0 から。
[[nodiscard]] LineWalk fresh_walk(core::Language language, bool from_first_line, bool lexing,
                                  bool brackets)
{
    return LineWalk{lexing ? std::optional{core::lex_start_state(language, from_first_line)}
                           : std::nullopt,
                    brackets ? std::optional<std::size_t>{0} : std::nullopt};
}
} // namespace

LineWalk line_walk_begin(const core::TextBuffer &text, const SyntaxStateCache &key,
                         std::optional<SyntaxStateCache> &cache, std::size_t &lexed)
{
    const bool lexing = core::has_lexer(key.language);
    const bool brackets = key.depth.has_value();
    if ((!lexing && !brackets) || key.line.value == 0)
    {
        return LineWalk{};
    }
    const bool kept = cache.has_value() && continues(key, cache.value(), brackets);
    const std::size_t start = kept ? cache.value().line.value : backfill_start(key, brackets);
    LineWalk walk = kept ? kept_walk(cache.value(), lexing, brackets)
                         : fresh_walk(key.language, start == 1, lexing, brackets);
    for (std::size_t line = start; line < key.line.value; ++line)
    {
        walk = passed(text, key.language, walk, core::LineNumber{line});
    }
    lexed += lexing ? key.line.value - start : 0;
    cache = SyntaxStateCache{key.tab, key.language, key.line, walk.lex.value_or(core::LexState{}),
                             walk.depth};
    return walk;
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
                               brackets ? std::optional<std::size_t>{0} : std::nullopt};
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
