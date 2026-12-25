// scope `--vim-search` の単体テスト（ADR 0042 決定 2）。
#include "Appearance.hpp"
#include "Column.hpp"
#include "CommandEdit.hpp"
#include "EditCommand.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExFailure.hpp"
#include "ExResult.hpp"
#include "InputLinePrompt.hpp"
#include "InputLineView.hpp"
#include "LineNumber.hpp"
#include "LiteralPattern.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "Selection.hpp"
#include "StoreVimRegister.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "VimMatchRequest.hpp"
#include "VimMode.hpp"
#include "VimPattern.hpp"
#include "VimPatternFailure.hpp"
#include "VimPatternLimits.hpp"
#include "VimPatternMatch.hpp"
#include "VimPatternRoute.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimSearch.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchHit.hpp"
#include "VimSearchNoticeKind.hpp"
#include "VimSearchObject.hpp"
#include "VimSearchObjectFrom.hpp"
#include "VimSearchObjectRequest.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VimWordMotion.hpp"

#include "VimFixtureTable.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
using nenenib::application::EditorFrame;
using nenenib::core::Column;
using nenenib::core::LineNumber;
using nenenib::core::Offset;
using nenenib::core::OffsetRange;
using nenenib::core::TextBuffer;
using nenenib::core::TextPosition;
using nenenib::core::vim_find_match;
using nenenib::core::vim_string_at;
using nenenib::core::vim_word_at;
using nenenib::core::VimMatchRequest;
using nenenib::core::VimMode;
using nenenib::core::VimPattern;
using nenenib::core::VimPatternCase;
using nenenib::core::VimPatternFailure;
using nenenib::core::VimPatternMatch;
using nenenib::core::VimRegister;
using nenenib::core::VimRegisterKind;
using nenenib::core::VimSearchDirection;
using nenenib::core::VimSearchHit;

namespace core = nenenib::core;

// ---------------------------------------------------------------- 検索（Issue #100・ADR 0032）

// 照合器の答えは「行の中の一致の始まり」。パターンが部分集合の外なら検査そのものを落とす。
[[nodiscard]] std::optional<std::size_t> matched_begin(std::string_view pattern,
                                                       std::string_view line, std::size_t from)
{
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(parsed.has_value(), "the measured pattern is inside the supported subset");
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    const auto match = parsed.value().matched(line, from);
    return match.has_value() ? std::optional<std::size_t>{match.value().begin} : std::nullopt;
}

[[nodiscard]] std::optional<VimSearchHit> searched(std::string_view text, std::size_t from,
                                                   std::string_view pattern,
                                                   VimSearchDirection direction)
{
    const auto buffer = TextBuffer::from_utf8(text);
    const auto parsed = VimPattern::parse(pattern, direction, VimPatternCase::sensitive);
    expect(buffer.has_value() && parsed.has_value(), "the searched body and pattern are valid");
    if (!buffer.has_value() || !parsed.has_value())
    {
        return std::nullopt;
    }
    const auto hit =
        vim_find_match(buffer.value(), parsed.value(),
                       VimMatchRequest{buffer.value().position_of(Offset{from}), direction, 1});
    return hit.has_value() ? std::optional<VimSearchHit>{hit.value()} : std::nullopt;
}

// 着いた位置を本文のバイト位置で読む（期待値をバイトで書くため）。
[[nodiscard]] Offset landed(std::string_view text, const VimSearchHit &hit)
{
    const auto buffer = TextBuffer::from_utf8(text);
    return buffer.has_value() ? buffer.value().offset_of(hit.position) : Offset{0};
}

[[nodiscard]] bool found_at(std::string_view text, std::size_t from, std::string_view pattern,
                            std::size_t expected)
{
    const auto hit = searched(text, from, pattern, VimSearchDirection::forward);
    return hit.has_value() && landed(text, hit.value()) == Offset{expected};
}

[[nodiscard]] bool found_back_at(std::string_view text, std::size_t from, std::string_view pattern,
                                 std::size_t expected)
{
    const auto hit = searched(text, from, pattern, VimSearchDirection::backward);
    return hit.has_value() && landed(text, hit.value()) == Offset{expected};
}

[[nodiscard]] bool rejects(std::string_view pattern, VimPatternFailure failure)
{
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    return !parsed.has_value() && parsed.error() == failure;
}

// 決定 4 の部分集合。期待値は固定 Vim 9.1 の 218 ケース（out/issue100-oracle）から取った桁。
void verify_vim_pattern_subset()
{
    const std::string_view three = "one two three";
    expect(matched_begin("^four", "four five six", 0) == std::optional<std::size_t>{0},
           "the caret anchors at the start of the line");
    expect(!matched_begin("o^n", three, 0).has_value(),
           "the caret in the middle is just a character");
    expect(matched_begin("three$", three, 0) == std::optional<std::size_t>{8},
           "the dollar anchors at the end of the line");
    expect(!matched_begin("three$four", three, 0).has_value(),
           "the dollar in the middle is a character");
    expect(matched_begin("t.o", three, 0) == std::optional<std::size_t>{4},
           "a dot is one character");
    expect(matched_begin("f.*e", "four five six", 0) == std::optional<std::size_t>{0},
           "a star is greedy and backs off until the rest fits");
    expect(matched_begin("fo*bar", "foo foobar barfoo foo", 0) == std::optional<std::size_t>{4},
           "a star repeats the atom before it");
    expect(matched_begin("fz*oo", "foo foobar barfoo foo", 0) == std::optional<std::size_t>{0},
           "a star allows zero of the atom before it");
    const std::string_view mixed = "a1b2c3";
    expect(matched_begin("[abc]", mixed, 0) == std::optional<std::size_t>{0}, "a character set");
    expect(matched_begin("[a-c]1", mixed, 0) == std::optional<std::size_t>{0}, "a set range");
    expect(matched_begin("[^a-z]", mixed, 0) == std::optional<std::size_t>{1}, "a negated set");
    expect(matched_begin("[0-9]*c", mixed, 0) == std::optional<std::size_t>{3}, "a repeated set");
    expect(matched_begin("[", "[bracket] {brace}", 0) == std::optional<std::size_t>{0},
           "an unclosed set is the bracket itself");
    expect(matched_begin("\\[bracket", "[bracket] {brace}", 0) == std::optional<std::size_t>{0},
           "an escaped bracket is the character");
    expect(matched_begin("\\d", mixed, 0) == std::optional<std::size_t>{1}, "a digit class");
    expect(matched_begin("\\D", mixed, 0) == std::optional<std::size_t>{0}, "a non-digit class");
    expect(matched_begin("\\w", mixed, 0) == std::optional<std::size_t>{0}, "a word byte class");
    expect(matched_begin("\\W", "x.y.z", 0) == std::optional<std::size_t>{1}, "a non-word class");
    expect(matched_begin("\\s", "[bracket] {brace}", 0) == std::optional<std::size_t>{9},
           "a blank class");
    expect(matched_begin("\\S", " x", 0) == std::optional<std::size_t>{1}, "a non-blank class");
    expect(matched_begin("a\\*b", "a*b c", 0) == std::optional<std::size_t>{0},
           "an escaped star is the character");
    expect(matched_begin("a\\/b", "a/b c", 0) == std::optional<std::size_t>{0},
           "an escaped separator is the character");
    expect(matched_begin("a\\\\b", "a\\b c", 0) == std::optional<std::size_t>{0},
           "an escaped backslash is the character");
    expect(matched_begin("x\\.y", "x.y.z", 0) == std::optional<std::size_t>{0},
           "an escaped dot is the character");
    expect(matched_begin("foo", "Foo foo", 0) == std::optional<std::size_t>{4},
           "the search is case sensitive (noignorecase)");
}

[[nodiscard]] bool match_range_is(std::string_view pattern, std::string_view line, std::size_t from,
                                  std::pair<std::size_t, std::size_t> expected)
{
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(parsed.has_value(), "the priority test uses a supported pattern");
    if (!parsed.has_value())
    {
        return false;
    }
    const auto match = parsed.value().matched(line, from);
    return match.has_value() && match.value().begin == expected.first &&
           match.value().end == expected.second;
}

void verify_vim_pattern_priority()
{
    expect(match_range_is(".*a", "baacaa", 0, {0, 6}),
           "a greedy consuming branch continues beyond its first acceptance");
    expect(match_range_is("a*b*", "baaabbb", 0, {0, 1}),
           "the leftmost beginning wins over a later longer match");
    expect(match_range_is("a*.*a*", "aaabaa", 0, {0, 6}),
           "several stars retain greedy priority after their paths meet");
    expect(match_range_is(".*a.*b", "ababbz", 0, {0, 5}),
           "two greedy stars stop at the last fitting suffix");
    expect(match_range_is("a*a*a*b", "aaab", 0, {0, 4}),
           "repeated identical atoms back off to a successful suffix");
    expect(match_range_is("a*a*a*", "aaab", 0, {0, 3}),
           "an early empty acceptance cannot replace a higher priority consuming branch");
    expect(match_range_is("ab*bc*", "abbbccx", 0, {0, 6}),
           "a greedy repeated atom leaves the required following literal");
    expect(match_range_is("[ab]*a", "abba", 0, {0, 4}),
           "a repeated set shares the same consuming priority");
    expect(match_range_is("\\<a*b*\\>", " aaabb!", 0, {1, 6}),
           "word conditions surround repeated atoms at the same byte position");
    expect(match_range_is("[日本]*本", "日日本本z", 0, {0, 12}),
           "a greedy set and suffix advance through complete Japanese code points");
    expect(match_range_is("日*🖋*", "日日🖋🖋x", 0, {0, 14}),
           "BMP and supplementary repetitions preserve byte endpoints");
}

// 原子 1 つに付く量（ADR 0184 の決定 2）。範囲は Vim 9.1 の matchstrpos の実測（#1566 の G4・
// docs/quality/vim-pattern-syntax-2026-11-12.md の q- の行）。
void verify_vim_pattern_quantifier_ranges()
{
    expect(match_range_is("a\\+", "baaac a", 0, {1, 4}) &&
               match_range_is("a\\+", "baaac a", 4, {6, 7}),
           "one or more is greedy");
    expect(match_range_is("a\\=", "baaac", 0, {0, 0}) && match_range_is("a\\?", "baaac", 1, {1, 2}),
           "zero or one is greedy and may be empty");
    expect(match_range_is("colou\\=r", "color colour", 1, {6, 12}), "an optional letter");
    expect(match_range_is("a\\{2}", "a aa aaa", 0, {2, 4}) &&
               match_range_is("a\\{2,}", "a aa aaaa", 5, {5, 9}) &&
               match_range_is("a\\{,3}", "aaaa", 0, {0, 3}) &&
               match_range_is("a\\{2,3}", "aaaa", 0, {0, 3}) &&
               match_range_is("a\\{2\\}", "aaa", 0, {0, 2}),
           "brace counts take the measured ranges");
    expect(match_range_is("a\\{}", "baab", 1, {1, 3}) &&
               match_range_is("a\\{,}", "baab", 1, {1, 3}),
           "empty braces are a star");
    expect(match_range_is("a\\{3,1}", "aaaa", 0, {0, 3}) &&
               match_range_is("a\\{0}b", "ab", 0, {1, 2}),
           "reversed limits swap and a zero count drops the atom");
    expect(match_range_is("a\\{-}", "aaa", 0, {0, 0}) &&
               match_range_is("a\\{-1,}", "aaa", 0, {0, 1}) &&
               match_range_is("a\\{-2,3}", "aaaaa", 0, {0, 2}) &&
               match_range_is(".\\{-}c", "abcabc", 0, {0, 3}) &&
               match_range_is("a.\\{-}b", "aXbYb", 0, {0, 3}),
           "the lazy forms take the shortest match");
    expect(match_range_is("[0-9]\\+", "ab 123 4", 0, {3, 6}) &&
               match_range_is("\\s\\+$", "foo   ", 0, {3, 6}) &&
               match_range_is("あ\\+", "いああああう", 0, {3, 15}),
           "sets and wide characters repeat whole code points");
    expect(match_range_is("e\xCC\x81\\+",
                          "xe\xCC\x81"
                          "e\xCC\x81y",
                          0, {1, 7}) &&
               match_range_is("e\\+",
                              "xe\xCC\x81"
                              "eey",
                              0, {4, 6}) &&
               match_range_is(".\\{2}",
                              "xe\xCC\x81"
                              "e\xCC\x81y",
                              0, {0, 4}),
           "a multi after a composed character repeats the whole character");
    expect(match_range_is("^\\+a", "aa", 0, {0, 1}) && match_range_is("\\<\\+a", "ab", 0, {0, 1}) &&
               match_range_is("^\\=a", "ba", 0, {1, 2}),
           "a multi on an anchor keeps it once or drops it at zero");
    expect(match_range_is("a\\{30}", std::string(40, 'a'), 0, {0, 30}), "a count of thirty");
}

// 量の失敗の形（E554 / E866 / E871 / E363・ADR 0184 の決定 2）と、開いた後の原子の数の上限を
// 試験から注入した too_complex。
void verify_vim_pattern_quantifier_failures()
{
    expect(rejects("a\\{", VimPatternFailure::brace) &&
               rejects("a\\{x}", VimPatternFailure::brace) &&
               rejects("a\\{1,2,3}", VimPatternFailure::brace) &&
               rejects("a\\{-", VimPatternFailure::brace),
           "a broken brace is E554");
    expect(rejects("\\+a", VimPatternFailure::misplaced) &&
               rejects("\\{2}a", VimPatternFailure::misplaced) &&
               rejects("\\(\\+a\\)", VimPatternFailure::misplaced) &&
               rejects("ba\\{0}\\+", VimPatternFailure::misplaced) &&
               rejects("ba\\{0}*", VimPatternFailure::misplaced),
           "a multi with no atom before it is E866");
    expect(rejects("a\\+\\+", VimPatternFailure::multi_after_multi) &&
               rejects("a*\\+", VimPatternFailure::multi_after_multi) &&
               rejects("a\\{1}\\{2}", VimPatternFailure::multi_after_multi) &&
               rejects("a**", VimPatternFailure::multi_after_multi) &&
               rejects("a\\=*", VimPatternFailure::multi_after_multi) &&
               rejects("^\\+\\+", VimPatternFailure::multi_after_multi),
           "a multi after a multi is E871, including a doubled star");
    expect(VimPattern::parse("^**", VimSearchDirection::forward, VimPatternCase::sensitive)
               .has_value(),
           "a star after the leading caret is a character, so the next star is a multi");
    // `\c` `\C` は項目の間で読まれ、直後の量は付く原子が無い（Vim 9.1 の nfa_regconcat・実測）。
    expect(rejects("a\\c\\+", VimPatternFailure::misplaced) &&
               rejects("a\\C\\{2}", VimPatternFailure::misplaced) &&
               rejects("a\\c\\=", VimPatternFailure::misplaced) &&
               rejects("a\\c*", VimPatternFailure::misplaced) &&
               rejects("^\\c*", VimPatternFailure::misplaced) &&
               rejects("a*\\c*", VimPatternFailure::misplaced) &&
               rejects("a\\c\\C\\+", VimPatternFailure::misplaced),
           "a multi right after \\c or \\C is E866");
    expect(match_range_is("\\c*", "b*Ab", 0, {1, 2}) &&
               match_range_is("\\(\\c*\\)", "b*Ab", 0, {1, 2}),
           "a star after \\c at the start or after \\( stays a character");
    expect(match_range_is("\\ca\\+", "bAAb", 0, {1, 3}) &&
               match_range_is("a\\+\\c", "bAAb", 0, {1, 3}),
           "\\c before the atom or after the multi still folds the case");
    const auto parsed = [](std::string_view text, std::size_t limit)
    {
        return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive,
                                 nenenib::core::VimPatternLimits{.atoms = limit});
    };
    expect(parsed("a\\{4}", 4).has_value() &&
               parsed("a\\{5}", 4) == std::unexpected(VimPatternFailure::too_complex) &&
               parsed("ab\\{,3}", 4).has_value() &&
               parsed("ab\\{,4}", 4) == std::unexpected(VimPatternFailure::too_complex) &&
               parsed("abcdef", 4).has_value(),
           "the opened atoms are counted against the limit, a pattern without a multi is not");
    expect(
        rejects("a\\{1025}", VimPatternFailure::too_complex) &&
            rejects("a\\{99999999999999999999}", VimPatternFailure::too_complex) &&
            VimPattern::parse("a\\{1024}", VimSearchDirection::forward, VimPatternCase::sensitive)
                .has_value(),
        "the product limit is vim_pattern_atom_limit atoms");
}

// 量の付いたパターンの道と上限（ADR 0184 の決定 1・2）。上限のある量は longest_bytes を持ち、
// 量の写しだけの列は literal の速道に乗る。
void verify_vim_pattern_quantifier_bounds()
{
    const auto parsed = [](std::string_view text)
    { return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive); };
    expect(parsed("a\\{2}b").value().literal_bytes() == std::optional<std::string>{"aab"} &&
               !parsed("a\\+").value().literal_bytes().has_value() &&
               !parsed("a\\=").value().literal_bytes().has_value(),
           "only a fixed count stays a literal run");
    expect(parsed("a\\{2,3}").value().longest_bytes() == std::optional<std::size_t>{12} &&
               !parsed("a\\{2,}").value().longest_bytes().has_value() &&
               !parsed("a\\{-}").value().longest_bytes().has_value() &&
               parsed("e\xCC\x81\\{2}").value().longest_bytes() == std::optional<std::size_t>{16},
           "longest_bytes counts the copies and the composed characters");
    expect(match_range_is("\\(a\\+\\)b", "xaaab", 0, {1, 5}), "a group around a repeated atom");
}

// 決定 1 の道の選び方の表（ADR 0184）。量の無いパターンは今の 2 本（後戻りしない列か `*` の
// 状態集合）のどちらかを通り、原子の数も量を足す前の parse と同じ。量の付いた 4 行は、開いた
// 後の道と数が決めたとおりかを見る。
void verify_vim_pattern_routes()
{
    using core::VimPatternRoute;
    constexpr std::array<std::tuple<std::string_view, VimPatternRoute, std::size_t>, 20> table{{
        {"", VimPatternRoute::sequence, 0},         {"abc", VimPatternRoute::sequence, 3},
        {"a.c", VimPatternRoute::sequence, 3},      {"[a-c]x", VimPatternRoute::sequence, 2},
        {"^ab$", VimPatternRoute::sequence, 4},     {"\\<foo\\>", VimPatternRoute::sequence, 5},
        {"^*", VimPatternRoute::sequence, 2},       {"a\\*b", VimPatternRoute::sequence, 3},
        {"\\(a\\)b", VimPatternRoute::sequence, 2}, {"\\(*\\)", VimPatternRoute::sequence, 1},
        {"a\\/b", VimPatternRoute::sequence, 3},    {"e\xCC\x81", VimPatternRoute::sequence, 2},
        {"a*", VimPatternRoute::states, 1},         {".*", VimPatternRoute::states, 1},
        {"x*y*", VimPatternRoute::states, 2},       {"\\ca*b", VimPatternRoute::states, 2},
        {"a\\{2}", VimPatternRoute::sequence, 2},   {"a\\+", VimPatternRoute::states, 2},
        {"a\\{1,3}", VimPatternRoute::states, 3},   {"a\\{-}", VimPatternRoute::lazy_states, 1},
    }};
    for (const auto &[text, route, atoms] : table)
    {
        const auto parsed =
            VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive);
        expect(parsed.has_value() && parsed.value().route() == route &&
                   parsed.value().atom_count() == atoms,
               "a pattern takes the route and atom count the table decides");
    }
}

// 選択と群の量の道（ADR 0184 の決定 1・3）。選択か群の量を含むパターンだけが命令の列の道を通り、
// `\%(` だけのパターンと段 1 までの構文は今の道のまま（verify_vim_pattern_routes の 20
// 行は変えない）。
void verify_vim_pattern_program_routes()
{
    using core::VimPatternRoute;
    constexpr std::array<std::pair<std::string_view, VimPatternRoute>, 10> table{{
        {"a\\|b", VimPatternRoute::program},
        {"\\(ab\\)\\+", VimPatternRoute::program},
        {"\\(a\\)*", VimPatternRoute::program},
        {"\\%(a\\|b\\)c", VimPatternRoute::program},
        {"\\(a\\)\\{0}b", VimPatternRoute::program},
        {"\\(a\\)\\{-}", VimPatternRoute::program},
        {"\\%(ab\\)", VimPatternRoute::sequence},
        {"\\%(a*\\)b", VimPatternRoute::states},
        {"\\(a\\)\\(b\\)", VimPatternRoute::sequence},
        {"a\\{-1,}", VimPatternRoute::lazy_states},
    }};
    for (const auto &[text, route] : table)
    {
        const auto parsed =
            VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive);
        const bool program = parsed.has_value() && parsed.value().instruction_count() > 0;
        expect(parsed.has_value() && parsed.value().route() == route &&
                   program == (route == VimPatternRoute::program),
               "a branch or a multi on a group takes the program route, nothing else does");
    }
    // 通常モードの Ctrl+F / Ctrl+H は `\` を逃がすので、選択も群の量も届かない（決定 10）。
    const auto typed = VimPattern::parse(
        nenenib::core::literal_pattern("a\\|b\\(c\\)*", VimSearchDirection::forward),
        VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(typed.has_value() && typed.value().route() == VimPatternRoute::sequence &&
               typed.value().matched("xa\\|b\\(c\\)*", 0).has_value(),
           "the find box escapes a backslash so the program route is never reached");
}

// 選択の優先（最も左 → 最初に当たる枝・Vim 9.1 の実測・`out/1603-impl/measured.md`）。
void verify_vim_pattern_alternation_priority()
{
    expect(match_range_is("a\\|ab", "abc", 0, {0, 1}) &&
               match_range_is("ab\\|a", "abc", 0, {0, 2}) &&
               match_range_is("a\\|b", "ba", 0, {0, 1}),
           "the leftmost start wins, then the first branch that matches");
    expect(match_range_is("\\(ab\\|abc\\)d", "abcd", 0, {0, 4}),
           "a failed tail goes back into the next branch");
    expect(match_range_is("\\|a", "ba", 0, {0, 0}) && match_range_is("a\\|", "ba", 0, {0, 0}) &&
               match_range_is("a\\|", "ba", 1, {1, 2}),
           "an empty branch matches the empty text where nothing earlier wins");
    expect(
        match_range_is("^a\\|b$", "cab", 0, {2, 3}) && match_range_is("x\\|^b", "ba", 0, {0, 1}) &&
            match_range_is("a$\\|b", "ba", 0, {0, 1}) && match_range_is("a$\\|b", "ba", 1, {1, 2}),
        "^ after \\| and $ before \\| are anchors");
    expect(match_range_is("a\\|*b", "x*b", 0, {1, 3}) && match_range_is("x\\|^*a", "*a", 0, {0, 2}),
           "a star right after \\| or after its ^ is a character");
    expect(match_range_is("\\(\\|a\\)\\+", "aa", 0, {0, 0}) &&
               match_range_is("\\(a\\|\\)*", "aab", 0, {0, 2}) &&
               match_range_is("\\(a*\\)*", "aaa", 0, {0, 3}),
           "an empty iteration runs once and does not loop forever");
    expect(match_range_is("\\(a\\|b\\)\\{-1,}", "abab", 0, {0, 1}) &&
               match_range_is("\\(ab\\)\\{-}", "abab", 0, {0, 0}) &&
               match_range_is("\\(a\\|b\\)\\{-}c", "abc", 0, {0, 3}),
           "a lazy multi on a group takes the fewest iterations");
    expect(match_range_is("\\(a\\)\\{2,3}", "aaaa", 0, {0, 3}) &&
               match_range_is("\\(a\\)\\{0}b", "ab", 0, {1, 2}) &&
               match_range_is("\\(ab\\|a\\)\\{,50}c", "ababac", 0, {0, 6}),
           "a counted multi on a group copies the group like Vim");
}

[[nodiscard]] std::optional<std::string> captured_text(std::string_view pattern,
                                                       std::string_view line, std::size_t group)
{
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    const auto match = parsed.has_value() ? parsed.value().matched(line, 0)
                                          : std::optional<core::VimPatternMatch>{};
    if (!match.has_value())
    {
        return std::nullopt;
    }
    const auto captures = parsed.value().captured(line, match.value());
    const auto range =
        captures.has_value() ? captures.value().at(group) : std::optional<core::VimPatternMatch>{};
    if (!range.has_value())
    {
        return std::nullopt;
    }
    return std::string{line.substr(range.value().begin, range.value().end - range.value().begin)};
}

// 群の値は最後の周（ADR 0184 の決定 4・Vim 9.1 の実測）。
void verify_vim_pattern_group_iterations()
{
    expect(captured_text("\\(a\\|b\\)*", "abba", 1) == std::optional<std::string>{"a"},
           "a starred group keeps its last iteration");
    expect(captured_text("\\(a*\\)\\+", "aaa", 1) == std::optional<std::string>{""} &&
               captured_text("\\(a*\\)*", "aaa", 1) == std::optional<std::string>{""},
           "the empty iteration at the end is the last one (Vim's NFA)");
    expect(captured_text("\\(ab\\(c\\)\\=\\)\\+", "abcab", 1) == std::optional<std::string>{"ab"} &&
               captured_text("\\(ab\\(c\\)\\=\\)\\+", "abcab", 2) ==
                   std::optional<std::string>{"c"},
           "an inner group skipped in the last iteration keeps the earlier value");
    expect(captured_text("\\(\\(a\\)*\\)*", "aab", 1) == std::optional<std::string>{""} &&
               captured_text("\\(\\(a\\)*\\)*", "aab", 2) == std::optional<std::string>{"a"},
           "nested stars keep Vim's values");
    expect(!captured_text("\\(a\\)\\|b", "b", 1).has_value() &&
               captured_text("\\%(a\\|b\\)\\(c\\)", "bc", 1) == std::optional<std::string>{"c"},
           "a group not passed is empty and \\%( is not numbered");
    expect(captured_text("\\(a\\|ab\\)\\(c\\|bcd\\)\\(d*\\)", "abcd", 2) ==
                   std::optional<std::string>{"bcd"} &&
               captured_text("\\(a\\)\\{2,3}", "aaaa", 1) == std::optional<std::string>{"a"},
           "groups follow the leftmost-first path");
    const auto parsed =
        VimPattern::parse("\\(a\\|b\\)\\+", VimSearchDirection::forward, VimPatternCase::sensitive);
    const std::string line(64, 'a');
    const core::VimPatternMatch whole{0, line.size(), 0, line.size()};
    expect(parsed.has_value() &&
               !parsed.value().captured(line, whole, 4 * line.size()).has_value() &&
               parsed.value().captured(line, whole).has_value(),
           "the cell limit refuses a long match instead of an empty group");
}

// 選択と群の失敗（Vim 9.1 の番号）と上限（ADR 0184 の決定 3）。
void verify_vim_pattern_program_failures()
{
    expect(rejects("\\%(a", VimPatternFailure::unclosed_plain_group) &&
               rejects("\\(a\\|b", VimPatternFailure::group) &&
               rejects("\\(\\%(a\\)", VimPatternFailure::group) &&
               rejects("\\(\\%(a", VimPatternFailure::unclosed_plain_group) &&
               rejects("a\\|b\\)", VimPatternFailure::unmatched_close) &&
               rejects("\\%(a\\)\\)", VimPatternFailure::unmatched_close) &&
               rejects("\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)",
                       VimPatternFailure::too_many_groups),
           "unclosed and stray groups and a tenth group use Vim's numbers");
    expect(rejects("a\\|\\+", VimPatternFailure::misplaced) &&
               rejects("a\\|\\{2}", VimPatternFailure::misplaced) &&
               rejects("\\%(*a\\)", VimPatternFailure::misplaced) &&
               rejects("\\%(\\+a\\)", VimPatternFailure::misplaced) &&
               rejects("\\(a\\)\\{0}\\+", VimPatternFailure::misplaced) &&
               rejects("\\(a\\)\\c\\+", VimPatternFailure::misplaced),
           "a multi with nothing before it is E866");
    expect(rejects("\\(a\\)**", VimPatternFailure::multi_after_multi) &&
               rejects("\\(a\\)*\\+", VimPatternFailure::multi_after_multi) &&
               rejects("\\(a\\)\\{", VimPatternFailure::brace),
           "a multi after a group multi is E871 and a broken brace E554");
    const auto limited = [](std::string_view text, std::size_t instructions)
    {
        return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive,
                                 nenenib::core::VimPatternLimits{.instructions = instructions});
    };
    expect(limited("a\\|b", 5).has_value() &&
               limited("a\\|bc", 5) == std::unexpected(VimPatternFailure::too_complex) &&
               limited("abcdefgh", 2).has_value(),
           "the instructions are counted against the limit, a pattern without a branch is not");
    expect(
        VimPattern::parse("\\(a\\)\\{1365}", VimSearchDirection::forward, VimPatternCase::sensitive)
                .has_value() &&
            rejects("\\(a\\)\\{1366}", VimPatternFailure::too_complex) &&
            rejects("\\(\\(\\(a\\)\\{20}\\)\\{20}\\)\\{20}", VimPatternFailure::too_complex),
        "the product limit is vim_pattern_instruction_limit instructions");
    std::string nested;
    for (std::size_t depth = 0; depth < 65; ++depth)
    {
        nested += "\\%(";
    }
    nested += "a\\|b";
    for (std::size_t depth = 0; depth < 65; ++depth)
    {
        nested += "\\)";
    }
    expect(rejects(nested, VimPatternFailure::too_complex) &&
               VimPattern::parse(nested.substr(3, nested.size() - 5), VimSearchDirection::forward,
                                 VimPatternCase::sensitive)
                   .has_value(),
           "groups nest 64 deep at most");
}

// 命令の列の道の longest_bytes と literal_bytes（ADR 0184 の決定 3）。
void verify_vim_pattern_program_bounds()
{
    const auto parsed = [](std::string_view text)
    {
        return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive)
            .value();
    };
    expect(parsed("a\\|bc").longest_bytes() == std::optional<std::size_t>{8} &&
               parsed("\\(ab\\)\\{2}").longest_bytes() == std::optional<std::size_t>{16} &&
               parsed("\\(a\\)\\=b").longest_bytes() == std::optional<std::size_t>{8} &&
               !parsed("\\(ab\\)\\+").longest_bytes().has_value() &&
               !parsed("a*\\|b").longest_bytes().has_value(),
           "the longest match follows the longest branch and is unknown with a loop");
    expect(!parsed("foo\\|bar").literal_bytes().has_value() &&
               parsed("\\%(foo\\)").literal_bytes() == std::optional<std::string>{"foo"},
           "a branch has no literal bytes, a plain group alone keeps them");
}

void verify_vim_pattern_evaluation_bounds()
{
    expect(match_range_is(".*", "a🖋b", 1, {1, 6}),
           "a nonzero starting byte remains the leftmost eligible beginning");
    expect(match_range_is(".*", "a🖋b", 6, {6, 6}),
           "a repeated pattern accepts empty text at the line end");
    expect(match_range_is(".*", "", 0, {0, 0}), "an empty line permits an empty repetition");
    expect(match_range_is("", "a🖋b", 6, {6, 6}),
           "an empty pattern accepts the starting byte without a frontier");
    const auto repeated =
        VimPattern::parse(".*", VimSearchDirection::forward, VimPatternCase::sensitive).value();
    expect(!repeated.matched("a🖋b", 7).has_value(),
           "a starting byte beyond the line cannot match an empty repetition");
    const auto plain =
        VimPattern::parse("", VimSearchDirection::forward, VimPatternCase::sensitive).value();
    expect(!plain.matched("a🖋b", 7).has_value(),
           "a starting byte beyond the line cannot match an empty sequence");
    const auto anchored_pattern =
        VimPattern::parse("^a*$", VimSearchDirection::forward, VimPatternCase::sensitive).value();
    expect(!anchored_pattern.matched("baa", 0).has_value(),
           "a failed line-start condition cannot seed a later match");
    const std::string literal(16384, 'a');
    expect(match_range_is(literal, " " + literal, 0, {1, literal.size() + 1}),
           "a long literal is evaluated iteratively without a recursive stack");
}

// 語の境界は iskeyword ではなく文字の種類の表で切る（決定 4 の追記・ADR 0031 の決定 2）。
void verify_vim_pattern_word_boundaries()
{
    const std::string_view foos = "foo foobar barfoo foo";
    expect(matched_begin("\\<foo", foos, 0) == std::optional<std::size_t>{0}, "a word start");
    expect(matched_begin("\\<foo", foos, 1) == std::optional<std::size_t>{4},
           "a word start skips the middle of a word");
    expect(matched_begin("foo\\>", foos, 0) == std::optional<std::size_t>{0},
           "a word end holds where a blank follows");
    expect(matched_begin("foo\\>", foos, 1) == std::optional<std::size_t>{14},
           "a word end skips the middle of foobar");
    expect(matched_begin("\\<foo\\>", foos, 0) == std::optional<std::size_t>{0},
           "both anchors hold on a whole word");
    expect(matched_begin("\\<foo\\>", foos, 1) == std::optional<std::size_t>{18},
           "both anchors skip foobar and barfoo");
    expect(matched_begin("\\<ab\\>", "a_b ab", 0) == std::optional<std::size_t>{4},
           "the underscore is a word byte, so the first three bytes are one word");
    expect(matched_begin("\\<1\\>", "a1 1 a1", 0) == std::optional<std::size_t>{3},
           "digits are word bytes");
    // 種類が変われば境界になる。ADR 0032 の補足が「一致しない」と書いた例は実測では一致する。
    const std::string_view kana_kanji =
        "\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\xe6\xbc\xa2\xe5\xad\x97";
    expect(matched_begin("\\<\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\\>", kana_kanji, 0) ==
               std::optional<std::size_t>{0},
           "kana followed by kanji is a class change, so the word ends there");
    expect(matched_begin("\\<\xe6\xbc\xa2\xe5\xad\x97", kana_kanji, 0) ==
               std::optional<std::size_t>{9},
           "the same class change also starts a word");
}

// 未対応の構文は黙って別の意味にせず、閉じた失敗で拒否する（決定 4）。
void verify_vim_pattern_rejections()
{
    expect(rejects("\\(foo", VimPatternFailure::group) &&
               rejects("foo\\)", VimPatternFailure::unmatched_close) &&
               rejects("\\%(foo", VimPatternFailure::unclosed_plain_group),
           "an open group and a stray close are refused with Vim's numbers");
    expect(rejects("\\v(foo)", VimPatternFailure::magic), "very magic is refused");
    expect(rejects("\\Mfoo", VimPatternFailure::magic), "nomagic is refused");
    expect(rejects("\\%d1", VimPatternFailure::escape), "a percent escape is refused");
    expect(rejects("\\_foo", VimPatternFailure::escape), "a multiline escape is refused");
    expect(rejects("alpha\\n", VimPatternFailure::escape) &&
               rejects("[\\n]", VimPatternFailure::escape) &&
               rejects("[^a\\n]", VimPatternFailure::escape),
           "a newline escape is refused inside and outside a set (ADR 0184 stage 5)");
    expect(rejects("foo\\", VimPatternFailure::escape), "a trailing backslash is refused");
    expect(rejects("~", VimPatternFailure::previous_substitute),
           "the previous substitute is refused");
    expect(rejects("foo/e", VimPatternFailure::offset), "a forward offset is refused");
    expect(rejects("foo\xE3", VimPatternFailure::invalid_utf8),
           "a pattern cut inside a multibyte sequence is refused");
    const auto backward =
        VimPattern::parse("foo?e", VimSearchDirection::backward, VimPatternCase::sensitive);
    expect(!backward.has_value() && backward.error() == VimPatternFailure::offset,
           "a backward offset is refused at its own separator");
    const auto question =
        VimPattern::parse("a?b", VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(question.has_value() && question.value().matched("a?b c", 0).has_value(),
           "a question mark is a plain character in a forward search");
    // `\` の付いた区切りは文字そのもの（Vim の skip_regexp・#961）。
    const auto escaped =
        VimPattern::parse("a\\?b", VimSearchDirection::backward, VimPatternCase::sensitive);
    expect(escaped.has_value() && escaped.value().matched("a?b", 0).has_value() &&
               !escaped.value().matched("ab", 0).has_value(),
           "an escaped question mark is the character itself in a backward search");
}

// `\t` `\r` `\e` `\b` は 1 文字で、集合の中でも同じ（#1605・ADR 0032 の追補・Vim 9.1 の searchpos
// の実測）。集合の中の `\]` `\^` `\-` `\\` も 1 文字。CRLF の文書の行末の CR には `\r`
// が当たらない。
void verify_vim_pattern_abbreviations()
{
    expect(matched_begin("\\t", "ab\tcd", 0) == std::optional<std::size_t>{2} &&
               matched_begin("\\r", "ab\rcd", 0) == std::optional<std::size_t>{2} &&
               matched_begin("\\e",
                             "ab\x1B"
                             "cd",
                             0) == std::optional<std::size_t>{2} &&
               matched_begin("\\b", "ab\bcd", 0) == std::optional<std::size_t>{2},
           "the abbreviations are the tab, the carriage return, the escape and the backspace");
    expect(!matched_begin("\\t", "a\\tb", 0).has_value(),
           "a tab escape does not match a backslash and a t");
    expect(matched_begin("[\\t]", "ab\tcd", 0) == std::optional<std::size_t>{2} &&
               matched_begin("[^\\t ]", "\t \tab", 0) == std::optional<std::size_t>{3} &&
               matched_begin("[\\t-z]", "|~\t{", 0) == std::optional<std::size_t>{2},
           "an abbreviation inside a set is the same character, also as a range end");
    expect(matched_begin("[\\]]", "a]b", 0) == std::optional<std::size_t>{1} &&
               matched_begin("[\\^]", "a^b", 0) == std::optional<std::size_t>{1} &&
               matched_begin("[\\-]", "a-b", 0) == std::optional<std::size_t>{1} &&
               !matched_begin("[\\^]", "a\\b", 0).has_value() &&
               matched_begin("[\\\\]", "a\\b", 0) == std::optional<std::size_t>{1},
           "the escaped specials inside a set are one character each");
    expect(matched_begin("[\\a]", "\\a", 0) == std::optional<std::size_t>{0} &&
               matched_begin("[\\d]", "d", 0) == std::optional<std::size_t>{0} &&
               matched_begin("[\\x]", "\\", 0) == std::optional<std::size_t>{0},
           "other escapes inside a set are the backslash and the character");
    expect(matched_begin("[a\\]b", "x[a]bc", 0) == std::optional<std::size_t>{1},
           "an escaped closing bracket leaves the set unclosed and the bracket literal");
    expect(rejects("[\\d97]", VimPatternFailure::escape) &&
               rejects("[\\x61]", VimPatternFailure::escape) &&
               rejects("[\\u00e9]", VimPatternFailure::escape),
           "a numbered character inside a set is not read yet and is refused");
    expect(matched_begin("\\t\\+", "a\t\tb", 0) == std::optional<std::size_t>{1} &&
               !matched_begin("\\t\\{2}", "a\tb\tc", 0).has_value(),
           "a quantifier repeats the tab");
    expect(!searched("ab\r\nxy\r\n", 0, "\\r", VimSearchDirection::forward).has_value() &&
               found_at("ab\rcd\r\nxy\r\n", 0, "\\r", 2),
           "in a CRLF document the line end is not a carriage return, a lone one is");
    const auto literal =
        VimPattern::parse(nenenib::core::literal_pattern("\\t", VimSearchDirection::forward),
                          VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(literal.has_value() && literal.value().matched("a\\tb", 0).has_value() &&
               !literal.value().matched("a\tb", 0).has_value(),
           "the ordinary find escapes the backslash, so a typed \\t is a backslash and a t");
}

// 走査の規則（決定 4 の追記）。必要な桁に足りない一致は終端まで飛ばし、行の長さで打ち切る。
void verify_vim_search_scan()
{
    expect(found_at("aaaa", 0, "aa", 2), "four a characters find the overlap at the third column");
    expect(found_at("aaaaaa", 2, "aa", 4), "the scan restarts from the head of the line");
    const auto overlap = searched("ababa", 0, "aba", VimSearchDirection::forward);
    expect(overlap.has_value() && landed("ababa", overlap.value()) == Offset{0} &&
               overlap.value().wrapped,
           "skipping to the end of the match passes over the overlap and wraps");
    expect(found_at("abc", 0, ".*", 0), "an always-matching pattern does not move");
    expect(found_at("abc\ndef", 0, ".*", 4), "it does move to the next line");
    expect(found_at("abc\ndef", 0, "^a*", 4), "a zero-length match on the next line");
    expect(found_at("abc", 0, "a*", 1), "a zero-length match steps one character");
    expect(found_at("abc", 1, "a*", 2), "and the next one steps again");
    expect(found_at("alpha beta gamma", 0, "$", 16), "the dollar matches at the end of the line");
    expect(found_at("xa xa", 0, "xa", 3), "the second match on the same line");
    expect(found_at("xa xa", 3, "xa", 0), "and then it wraps to the first");
    expect(found_back_at("aaaa", 3, "a", 2), "backwards takes the last match before the cursor");
    expect(found_back_at("aaaa", 3, "aa", 2), "overlapping matches count backwards too");
    expect(found_back_at("xa xa", 3, "xa", 0), "a match at the cursor is not a backward match");
}

// 折り返しと向き（決定 3・4）。wrapscan は既定どおり有効で、越えたときだけ報せが出る。
void verify_vim_search_wrap()
{
    const std::string_view body = "alpha beta\nbeta gamma\ndelta beta";
    expect(found_at(body, 0, "beta", 6), "the first match after the caret");
    expect(found_at(body, 6, "beta", 11), "the next match is on the next line");
    const auto wrapped = searched(body, 31, "alpha", VimSearchDirection::forward);
    expect(wrapped.has_value() && landed(body, wrapped.value()) == Offset{0} &&
               wrapped.value().wrapped,
           "a forward search wraps from the bottom and says so");
    const auto plain = searched(body, 0, "beta", VimSearchDirection::forward);
    expect(plain.has_value() && !plain.value().wrapped, "a match below the caret does not wrap");
    expect(found_back_at(body, 31, "beta", 28), "a backward search stays on the line");
    const auto back = searched(body, 0, "gamma", VimSearchDirection::backward);
    expect(back.has_value() && landed(body, back.value()) == Offset{16} && back.value().wrapped,
           "a backward search wraps from the top and says so");
    expect(!searched(body, 0, "zzz", VimSearchDirection::forward).has_value(),
           "nothing is found for a pattern that is not there");
    expect(!searched(body, 0, "three.four", VimSearchDirection::forward).has_value(),
           "a match never crosses a line");
    const auto only = searched("solo word", 0, "solo", VimSearchDirection::forward);
    expect(only.has_value() && landed("solo word", only.value()) == Offset{0} &&
               only.value().wrapped,
           "the only match is the one under the caret, found by wrapping");
}

// UTF-8 と CRLF（決定 4・6）。CRLF は fixture にできないのでここで守る。
void verify_vim_search_encoding()
{
    const std::string_view kana = "\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86 \xe3\x81\x8b\xe3\x81\x8d"
                                  "\xe3\x81\x8f\n\xe6\xbc\xa2\xe5\xad\x97 \xe3\x81\x82\xe3\x81\x84"
                                  "\xe3\x81\x86";
    expect(found_at(kana, 0, "\xe3\x81\x82.\xe3\x81\x86", 27),
           "a dot matches one multibyte character");
    expect(found_at(kana, 0, "\xe6\xbc\xa2\xe5\xad\x97", 20), "a multibyte literal");
    expect(found_at(kana, 0, "[\xe3\x81\x82\xe3\x81\x8b]", 10), "a multibyte character set");
    expect(found_at(kana, 0, "\xe3\x81\x8f$", 16), "the dollar after a multibyte character");
    expect(found_at(kana, 0, "\\<\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\\>", 27),
           "word anchors around a multibyte word");
    // CRLF の本文では行の内容の終わりが CR の前なので、錨は CR に当たらない（保存形は変わらない）。
    expect(found_at("alpha\r\nbeta", 0, "beta", 7), "a search over CRLF finds the next line");
    const auto anchored = searched("alpha\r\nbeta", 0, "alpha$", VimSearchDirection::forward);
    expect(anchored.has_value() && landed("alpha\r\nbeta", anchored.value()) == Offset{0},
           "the dollar sits before the carriage return");
}

// 本文の側にだけ結合文字が続く当たりは一致にしない（#1138・Vim の NFA_MATCH の検査）。大小を
// 畳んでも同じで、パターンが結合文字を含めば今のまま。終わりだけを見るので `e.` は当たる。
[[nodiscard]] std::optional<std::size_t> composed_begin(std::string_view pattern,
                                                        std::string_view line, VimPatternCase cased)
{
    const auto parsed = VimPattern::parse(pattern, VimSearchDirection::forward, cased);
    expect(parsed.has_value(), "the composing pattern is inside the supported subset");
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    const auto match = parsed.value().matched(line, 0);
    return match.has_value() ? std::optional<std::size_t>{match.value().begin} : std::nullopt;
}

void verify_vim_pattern_composing()
{
    constexpr auto sensitive = VimPatternCase::sensitive;
    constexpr auto ignore = VimPatternCase::ignore;
    expect(composed_begin("e", "e\xcc\x81 E", sensitive) == std::optional<std::size_t>{},
           "a bare e does not stop on the base of an e with a mark");
    expect(composed_begin("e", "e\xcc\x81 e", sensitive) == std::optional<std::size_t>{4},
           "it stops on the bare e after it");
    expect(composed_begin("e", "E\xcc\x81 e", ignore) == std::optional<std::size_t>{4},
           "ignorecase still refuses the base of a marked capital");
    expect(composed_begin("E", "e\xcc\x81 E", ignore) == std::optional<std::size_t>{4},
           "and the folded pattern refuses the marked small letter");
    expect(composed_begin("e\xcc\x81", "e e\xcc\x81", sensitive) == std::optional<std::size_t>{2},
           "a pattern with the mark still matches the marked letter");
    expect(composed_begin("e.", "e\xcc\x81y", sensitive) == std::optional<std::size_t>{0},
           "the dot eats the mark, so the match ends on a character boundary");
    expect(composed_begin("ee*", "e\xcc\x81 ee", sensitive) == std::optional<std::size_t>{4},
           "the starred path refuses the end before the mark too");
    // 始まりは Vim の 1 文字の先頭だけで、`.` と集合は結合文字まで食べる（#1146）。literal の
    // `e` は基底だけを食べるので、上の `e.` は `.` が結合文字を食べて当たる。
    expect(composed_begin(".y", "x e\xcc\x81y", sensitive) == std::optional<std::size_t>{2},
           "a dot eats the whole marked letter, so the match starts on its base");
    expect(composed_begin("[e]", "x e\xcc\x81 e", sensitive) == std::optional<std::size_t>{2},
           "a bracket set eats the marked letter, unlike the bare literal");
    expect(composed_begin("[a-z]*y", "x e\xcc\x81y", sensitive) == std::optional<std::size_t>{2},
           "the starred path carries the set across the mark");
    expect(composed_begin("\\<.b",
                          "x -\xcc\x81"
                          "bb",
                          sensitive) == std::optional<std::size_t>{5},
           "a word start never sits on the mark and looks past it at the base");
    expect(composed_begin("\\<amma",
                          "x -\xef\xb8\x8f"
                          "amma",
                          sensitive) == std::optional<std::size_t>{6},
           "after a symbol with a variation selector the word starts at the letter");
}

[[nodiscard]] std::optional<VimPatternMatch>
composed_range(std::string_view pattern, std::string_view line, VimPatternCase cased)
{
    const auto parsed = VimPattern::parse(pattern, VimSearchDirection::forward, cased);
    expect(parsed.has_value(), "the composing-only pattern is inside the supported subset");
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    return parsed.value().matched(line, 0);
}

[[nodiscard]] bool spans(const std::optional<VimPatternMatch> &match, std::size_t begin,
                         std::size_t end)
{
    return match.has_value() && match.value().begin == begin && match.value().end == end;
}

// 基底の無い結合文字の原子（#1506・Vim 9.1 の NFA_COMPOSING の基底を無視する形・実測）。当たりは
// その結合文字を持つ 1 文字の頭から末尾までで、hlsearch と incsearch の塗りもこの範囲を使う。
void verify_vim_pattern_leading_composing()
{
    constexpr auto sensitive = VimPatternCase::sensitive;
    constexpr auto ignore = VimPatternCase::ignore;
    expect(spans(composed_range("゙", "x が ab", sensitive), 2, 8) &&
               spans(composed_range("́", "x É", ignore), 2, 5) &&
               spans(composed_range("́", "x é̂ y", sensitive), 2, 7),
           "a leading mark matches the whole character that carries it");
    expect(spans(composed_range("́̂", "x ế y", sensitive), 2, 7) &&
               !composed_range("゙゚", "x が ab", sensitive).has_value() &&
               !composed_range("a゙", "x が ab", sensitive).has_value(),
           "every mark of the run must be there, in any order, and a base still binds");
    expect(spans(composed_range(".́y", "x éy", sensitive), 2, 6) &&
               spans(composed_range("゙*b", "a ががb", sensitive), 2, 15) &&
               spans(composed_range("e*́", "x É é", sensitive), 2, 5),
           "a dot before the mark vanishes and the starred path carries the whole character");
    expect(!composed_range("́", "́a", sensitive).has_value() &&
               spans(composed_range("́", "́́a", sensitive), 0, 4) &&
               spans(composed_range("́", "è̂̃̄̅̆́ é", sensitive), 16, 19),
           "a lone mark is its own base and only the first six marks are looked at");
}

using RangeFinder = std::optional<OffsetRange> (*)(const TextBuffer &, Offset);

[[nodiscard]] std::string range_under(std::string_view text, std::size_t at, RangeFinder finder)
{
    const auto buffer = TextBuffer::from_utf8(text);
    expect(buffer.has_value(), "the word body is valid UTF-8");
    if (!buffer.has_value())
    {
        return {};
    }
    const auto range = finder(buffer.value(), Offset{at});
    if (!range.has_value())
    {
        return {};
    }
    return buffer.value().text_range(range.value().begin, range.value().end);
}

[[nodiscard]] std::string word_under(std::string_view text, std::size_t at)
{
    return range_under(text, at, &vim_word_at);
}

// 語が無いときの `*` / `#` の文字列（Issue #961・Vim の FIND_STRING）。
// 空白でない文字の上か後ろから、同じ種類の連なりの先頭まで戻り、空白の手前まで。
void verify_vim_search_string()
{
    expect(range_under("bar,)", 4, &vim_string_at) == ",)",
           "the string backs up over the run of its own class");
    expect(range_under("a  ;; b", 1, &vim_string_at) == ";;",
           "a blank takes the next non-blank run");
    expect(range_under("x ;:b y", 2, &vim_string_at) == ";:b",
           "the string runs on to the next blank");
    expect(range_under("a   \nb", 1, &vim_string_at).empty(),
           "trailing blanks have no string after them (it does not cross lines)");
    expect(word_under("\xef\xbc\x91\xef\xbc\x92 end", 0) == "\xef\xbc\x91\xef\xbc\x92",
           "full-width digits are a word, as in Vim's class table");
}

// `*` / `#` が使う語（決定 3）。空白と記号の上では同じ行の次の語で、行に語が無ければ無い。
void verify_vim_search_word()
{
    expect(word_under("foo bar\nbaz foo", 0) == "foo", "the word under the caret");
    expect(word_under("foo foobar barfoo foo", 1) == "foo",
           "the caret inside a word takes all of it");
    expect(word_under("alpha beta gamma", 5) == "beta", "a blank takes the next word on the line");
    expect(word_under("a.b x a.b", 1) == "b", "punctuation takes the next word too");
    expect(word_under("[bracket] {brace}", 0) == "bracket", "and so does a bracket");
    expect(word_under("   \nfoo", 0).empty(), "a blank line has no word (it does not cross lines)");
    expect(word_under("beta gamma beta  ", 16).empty(), "trailing blanks have no word after them");
    expect(word_under("\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\xe6\xbc\xa2\xe5\xad\x97", 0) ==
               "\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86",
           "the word is the run of one character class");
    expect(word_under("a1_b c a1_b", 0) == "a1_b", "digits and underscores are one word");
    expect(word_under("foo-bar x foo-bar", 3) == "bar", "the hyphen takes the word after it");
}

[[nodiscard]] bool message_is(const EditorFrame &frame, std::string_view text)
{
    return frame.command_message.has_value() && frame.command_message.value().text() == text;
}

[[nodiscard]] bool register_is(const EditorController &controller, std::string_view text,
                               std::string_view kind)
{
    return controller.vim_state().unnamed_register.value().text == text &&
           vim_register_kind(controller.vim_state().unnamed_register.value()) == kind;
}

// 決定 3 の到達位置・向き・回数。
void verify_vim_search_keys()
{
    const std::string body = "alpha beta\nbeta gamma\ndelta beta";
    Editing forward;
    open_vim_document(forward, body);
    EditorController &first = forward.controller();
    vim_replay(first, "/beta<CR>");
    expect(caret_at(first.frame(), 1, 7) && vim_body(first.frame()) == body,
           "a forward search moves to the next match and leaves the body alone");
    vim_replay(first, "n");
    expect(caret_at(first.frame(), 2, 1), "n keeps the direction");
    vim_replay(first, "N");
    expect(caret_at(first.frame(), 1, 7), "N takes the opposite direction");
    vim_replay(first, "/<CR>");
    expect(caret_at(first.frame(), 2, 1), "an empty pattern reuses the previous one");
    Editing backward;
    open_vim_document(backward, body);
    EditorController &second = backward.controller();
    vim_replay(second, "G$?beta<CR>");
    expect(caret_at(second.frame(), 3, 7), "a backward search moves to the previous match");
    vim_replay(second, "n");
    expect(caret_at(second.frame(), 2, 1), "n after ? keeps going backwards");
    vim_replay(second, "N");
    expect(caret_at(second.frame(), 3, 7), "N after ? goes forwards");
    Editing counted;
    open_vim_document(counted, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &third = counted.controller();
    vim_replay(third, "3/aaa<CR>");
    expect(caret_at(third.frame(), 1, 1), "a count takes the third match, which wraps");
    Editing repeated;
    open_vim_document(repeated, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &fourth = repeated.controller();
    vim_replay(fourth, "/aaa<CR>3n");
    expect(caret_at(fourth.frame(), 2, 5), "a count on n multiplies the same way");
}

// 決定 3 のオペレータ（exclusive）と VISUAL の端点。
void verify_vim_search_operators()
{
    Editing removed;
    open_vim_document(removed, "alpha beta gamma");
    EditorController &first = removed.controller();
    vim_replay(first, "d/gamma<CR>");
    expect(vim_body(first.frame()) == "gamma" && register_is(first, "alpha beta ", "v") &&
               caret_at(first.frame(), 1, 1),
           "an operator takes the range up to the match (exclusive)");
    vim_replay(first, "u");
    expect(vim_body(first.frame()) == "alpha beta gamma", "and it is one undo unit");
    Editing yanked;
    open_vim_document(yanked, "alpha beta gamma");
    EditorController &second = yanked.controller();
    vim_replay(second, "y/gamma<CR>");
    expect(vim_body(second.frame()) == "alpha beta gamma" &&
               register_is(second, "alpha beta ", "v"),
           "a yank through a search leaves the body alone");
    Editing changed;
    open_vim_document(changed, "alpha beta gamma");
    EditorController &third = changed.controller();
    vim_replay(third, "c/gamma<CR>ZZ<Esc>");
    expect(vim_body(third.frame()) == "ZZgamma", "a change through a search opens INSERT");
    Editing linewise;
    open_vim_document(linewise, "foo bar\nbaz qux");
    EditorController &fourth = linewise.controller();
    vim_replay(fourth, "d/baz<CR>");
    expect(vim_body(fourth.frame()) == "baz qux" && register_is(fourth, "foo bar\n", "V"),
           "a range that ends in column 1 from the indent becomes linewise");
    Editing shortened;
    open_vim_document(shortened, "foo bar\nbaz qux");
    EditorController &fifth = shortened.controller();
    vim_replay(fifth, "4ld/baz<CR>");
    expect(vim_body(fifth.frame()) == "foo \nbaz qux" && register_is(fifth, "bar", "v"),
           "and from the middle of the line it ends at the end of the previous line");
    Editing counted;
    open_vim_document(counted, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &sixth = counted.controller();
    vim_replay(counted.controller(), "2d/aaa<CR>");
    expect(register_is(sixth, "aaa bbb\nccc aaa\nddd ", "v"),
           "the operator count survives the input line");
    Editing empty;
    open_vim_document(empty, "foo bar");
    EditorController &seventh = empty.controller();
    vim_replay(seventh, "d/foo<CR>");
    expect(vim_body(seventh.frame()) == "foo bar" && register_is(seventh, "", ""),
           "a range that wraps onto itself changes neither the body nor the register");
    Editing visual;
    open_vim_document(visual, "alpha beta gamma");
    EditorController &eighth = visual.controller();
    vim_replay(eighth, "v/gamma<CR>");
    expect(eighth.frame().vim_mode == VimMode::visual, "VISUAL stays VISUAL while searching");
    vim_replay(eighth, "d");
    expect(vim_body(eighth.frame()) == "amma", "and the search moved the end of the selection");
    Editing visual_line;
    open_vim_document(visual_line, "alpha beta\nbeta gamma\ndelta beta");
    EditorController &ninth = visual_line.controller();
    vim_replay(ninth, "V/gamma<CR>d");
    expect(vim_body(ninth.frame()) == "delta beta", "a line VISUAL takes whole lines");
}

// 決定 3 の `*` / `#`。語の先頭から探すが、オペレータの範囲は元のキャレットから。
void verify_vim_search_word_keys()
{
    Editing star;
    open_vim_document(star, "foo bar\nbaz foo\nfoo qux");
    EditorController &first = star.controller();
    vim_replay(first, "*");
    expect(caret_at(first.frame(), 2, 5), "the star searches the word under the caret");
    vim_replay(first, "n");
    expect(caret_at(first.frame(), 3, 1), "and n keeps that pattern");
    Editing hash;
    open_vim_document(hash, "foo bar\nbaz foo\nfoo qux");
    EditorController &second = hash.controller();
    vim_replay(second, "G#");
    expect(caret_at(second.frame(), 2, 5), "the hash searches backwards");
    Editing bounded;
    open_vim_document(bounded, "foo foobar barfoo foo");
    EditorController &third = bounded.controller();
    vim_replay(third, "*");
    expect(caret_at(third.frame(), 1, 19),
           "the word is anchored, so foobar and barfoo are skipped");
    Editing pending;
    open_vim_document(pending, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &fourth = pending.controller();
    vim_replay(fourth, "d*");
    expect(vim_body(fourth.frame()) == "aaa\nddd aaa eee" &&
               register_is(fourth, "aaa bbb\nccc ", "v"),
           "an operator before the star takes the range to the match");
    Editing anchored;
    open_vim_document(anchored, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &fifth = anchored.controller();
    vim_replay(fifth, "G$d#");
    expect(vim_body(fifth.frame()) == "aaa bbb\nccc aaa\nddd aaa e" &&
               register_is(fifth, "ee", "v"),
           "the range ends at the original caret, not at the start of the word");
}

// 決定 5 の報せ。Vim にある文言は Vim のまま、未対応構文の拒否だけが本実装のもの。
void verify_vim_search_messages()
{
    Editing missing;
    open_vim_document(missing, "alpha beta\nbeta gamma\ndelta beta");
    EditorController &first = missing.controller();
    vim_replay(first, "/zzz<CR>");
    expect(message_is(first.frame(), "E486: Pattern not found: zzz") &&
               caret_at(first.frame(), 1, 1),
           "a pattern that is not there says so and does not move");
    vim_replay(first, "n");
    expect(message_is(first.frame(), "E486: Pattern not found: zzz"),
           "a failed search is still remembered, so n repeats the same failure");
    vim_replay(first, "x");
    expect(!first.frame().command_message.has_value(), "the next key clears the message");
    Editing fresh;
    open_vim_document(fresh, "alpha beta");
    EditorController &second = fresh.controller();
    vim_replay(second, "n");
    expect(message_is(second.frame(), "E35: No previous regular expression"),
           "n without a previous pattern says so");
    vim_replay(second, "/<CR>");
    expect(message_is(second.frame(), "E35: No previous regular expression"),
           "and so does an empty pattern");
    Editing wordless;
    open_vim_document(wordless, "   \nfoo");
    EditorController &third = wordless.controller();
    vim_replay(third, "*");
    expect(message_is(third.frame(), "E348: No string under cursor"),
           "the star on a blank line says there is no word");
    Editing wrapped;
    open_vim_document(wrapped, "alpha beta\nbeta gamma\ndelta beta");
    EditorController &fourth = wrapped.controller();
    vim_replay(fourth, "G$/alpha<CR>");
    expect(message_is(fourth.frame(), "search hit BOTTOM, continuing at TOP") &&
               caret_at(fourth.frame(), 1, 1),
           "a forward search that wraps says so");
    Editing backwards;
    open_vim_document(backwards, "alpha beta\nbeta gamma\ndelta beta");
    EditorController &fifth = backwards.controller();
    vim_replay(fifth, "?gamma<CR>");
    expect(message_is(fifth.frame(), "search hit TOP, continuing at BOTTOM") &&
               caret_at(fifth.frame(), 2, 6),
           "and so does a backward one");
    Editing refused;
    open_vim_document(refused, "foo foobar");
    EditorController &sixth = refused.controller();
    vim_replay(sixth, "/\\(foo<CR>");
    expect(message_is(sixth.frame(), "E54: Unmatched \\(") && caret_at(sixth.frame(), 1, 1),
           "an unsupported item is refused instead of meaning something else");
    vim_replay(sixth, "/foo/;x<CR>");
    expect(message_is(sixth.frame(), "E386: Expected '?' or '/' after ';'") &&
               caret_at(sixth.frame(), 1, 1),
           "a chained search needs its own separator and moves nothing");
}

// 'nowrapscan' の端の報せ（Vim 9.1 の e_search_hit_bottom_without_match_for_str ほか・#1561）。
void verify_vim_search_unwrapped_messages()
{
    Editing unwrapped;
    open_vim_document(unwrapped, "alpha beta\nbeta gamma\ndelta beta");
    EditorController &seventh = unwrapped.controller();
    vim_replay(seventh, ":set nows<CR>G$/alpha<CR>");
    expect(message_is(seventh.frame(), "E385: Search hit BOTTOM without match for: alpha") &&
               caret_at(seventh.frame(), 3, 10),
           "with nowrapscan a forward search stops at the bottom and says so");
    vim_replay(seventh, "gg?gamma<CR>");
    expect(message_is(seventh.frame(), "E384: Search hit TOP without match for: gamma") &&
               caret_at(seventh.frame(), 1, 1),
           "and a backward one stops at the top");
}

// 量の失敗の知らせ（ADR 0184 の決定 2・Vim 9.1 の NFA の文言）と、量の付いた検索の着地。
void verify_vim_search_quantifier_messages()
{
    Editing quantified;
    open_vim_document(quantified, "foo foobar");
    EditorController &controller = quantified.controller();
    vim_replay(controller, "/o**<CR>");
    expect(message_is(controller.frame(), "E871: (NFA regexp) Can't have a multi follow a multi") &&
               caret_at(controller.frame(), 1, 1),
           "a doubled star is E871 as in Vim 9.1");
    vim_replay(controller, "/o\\{x}<CR>");
    expect(message_is(controller.frame(), "E554: Syntax error in \\{...}"),
           "a broken brace is E554");
    vim_replay(controller, "/\\+o<CR>");
    expect(message_is(controller.frame(), "E866: (NFA regexp) Misplaced multi"),
           "a leading multi is E866");
    vim_replay(controller, "/o\\{2000}<CR>");
    expect(message_is(controller.frame(), "E363: pattern uses more memory than 'maxmempattern'"),
           "too many opened atoms is E363");
    vim_replay(controller, "/o\\+b<CR>");
    expect(caret_at(controller.frame(), 1, 6), "a quantified search lands on its match");
    vim_replay(controller, "/\\%(o<CR>");
    expect(message_is(controller.frame(), "E53: Unmatched \\%("), "an open \\%( is E53");
    vim_replay(controller, "/o\\)<CR>");
    expect(message_is(controller.frame(), "E55: Unmatched \\)"), "a stray \\) is E55");
    vim_replay(controller, "/\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)\\(\\)<CR>");
    expect(message_is(controller.frame(), "E872: (NFA regexp) Too many '('"),
           "a tenth group is E872");
    vim_replay(controller, "/bar\\|foo<CR>");
    expect(caret_at(controller.frame(), 1, 8), "a search with a branch lands on its match");
}

// ---------------------------------------------------------------- `\zs` `\ze`（ADR 0184 の決定 5）
// 期待は 2026-11-14 に Vim 9.1（-es -u NONE）の searchpos / :s / gn で測った値
// （作業木の out/1653-impl/vim-measure.md）。

// 決定 1 の表: `\zs` `\ze` を含むパターンだけが命令の列の道で、置き直した範囲を運ぶ（bounded）。
// 含まないパターンは道も原子の数も今のまま（verify_vim_pattern_routes と
// verify_vim_pattern_program_routes の行）で、bounded にならない。
void verify_vim_pattern_bound_routes()
{
    constexpr std::array<std::string_view, 7> bounded{{
        "foo\\zsbar",
        "\\zs",
        "a\\ze",
        "\\(a\\zsb\\)*c",
        "x\\|a\\zsb",
        "a\\zs\\=b",
        "\\%(a\\ze\\)",
    }};
    for (const std::string_view text : bounded)
    {
        const auto parsed =
            VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive);
        expect(parsed.has_value() && parsed.value().route() == core::VimPatternRoute::program &&
                   parsed.value().bounded() && !parsed.value().literal_bytes().has_value(),
               "a pattern with \\zs or \\ze takes the program route and carries its bounds");
    }
    constexpr std::array<std::string_view, 10> plain{{
        "",
        "foobar",
        "a*b",
        "a\\{-}",
        "a\\|b",
        "\\(a\\)*",
        "\\%(ab\\)",
        "\\zx",
        "z\\s",
        "a\\(z\\)s",
    }};
    for (const std::string_view text : plain)
    {
        const auto parsed =
            VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive);
        expect(!parsed.has_value() || !parsed.value().bounded(),
               "a pattern without \\zs \\ze does not carry bounds (decision 1)");
    }
}

[[nodiscard]] bool whole_range_is(std::string_view pattern, std::string_view line,
                                  std::pair<std::size_t, std::size_t> placed,
                                  std::pair<std::size_t, std::size_t> whole)
{
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    const auto match = parsed.has_value() ? parsed.value().matched(line, 0)
                                          : std::optional<core::VimPatternMatch>{};
    return match.has_value() && match.value().begin == placed.first &&
           match.value().end == placed.second && match.value().whole_begin == whole.first &&
           match.value().whole_end == whole.second;
}

// 置き直した範囲（`\zs` の最後が効く・`\zs` は前の `\ze` を消す・群の値は動かない）。
void verify_vim_pattern_bound_ranges()
{
    expect(whole_range_is("foo\\zsbar", "foobar", {3, 6}, {0, 6}) &&
               whole_range_is("foo\\zebar", "foobar", {0, 3}, {0, 6}) &&
               whole_range_is("x\\zsabc\\zex", "xabcx", {1, 4}, {0, 5}),
           "\\zs moves the start and \\ze the end, the whole match stays");
    expect(match_range_is("a\\zsb\\zsc", "abc", 0, {2, 3}) &&
               match_range_is("a\\zeb\\zec", "abc", 0, {0, 2}) &&
               match_range_is("a\\zeb\\zsc", "abc", 0, {2, 3}) &&
               match_range_is("a\\ze\\zsbc", "abc", 0, {1, 3}) &&
               match_range_is("a\\zs\\zebc", "abc", 0, {1, 1}) &&
               match_range_is("a\\zeb\\zsc\\zed", "abcd", 0, {2, 3}),
           "the last \\zs wins and clears an earlier \\ze, the last \\ze after it wins");
    expect(match_range_is("\\(a\\zsb\\)*c", "ababc", 0, {3, 5}) &&
               match_range_is("\\(a\\zsb\\)*c", "c", 0, {0, 1}) &&
               match_range_is("\\(a\\zeb\\)\\+", "abab", 0, {0, 3}) &&
               match_range_is("a\\(\\zs\\)*b", "ab", 0, {1, 2}) &&
               match_range_is("\\%(a\\zs\\|b\\)c", "ac bc", 0, {1, 2}) &&
               match_range_is("\\%(a\\zs\\|b\\)c", "ac bc", 2, {3, 5}) &&
               match_range_is("a\\zsb\\|ab", "ab", 0, {1, 2}) &&
               match_range_is("ab\\|a\\zsb", "ab", 0, {0, 2}),
           "a mark in a loop keeps the last iteration and a mark in a branch only that branch");
    expect(match_range_is("\\zs^a", "a^a", 0, {1, 3}) &&
               match_range_is("b$\\ze", "ab$", 0, {1, 3}) &&
               match_range_is("b\\ze$", "ab ab", 0, {4, 5}) &&
               match_range_is("a\\zs\\=b", "ab", 0, {1, 2}) &&
               match_range_is("a\\zs", "aaa", 1, {2, 2}),
           "^ after \\zs and $ before \\ze are characters, \\= after a mark is that mark");
    expect(captured_text("\\(a\\)\\zsb", "ab", 1) == std::optional<std::string>{"a"} &&
               captured_text("\\(a\\)\\zsb", "ab", 0) == std::optional<std::string>{"b"} &&
               captured_text("\\(a\\zsb\\)c", "abc", 1) == std::optional<std::string>{"ab"} &&
               captured_text("\\(a\\zsb\\)c", "abc", 0) == std::optional<std::string>{"bc"},
           "groups keep their values and group 0 is the placed match");
    // `\zs` は群の開きと同じく同じ位置で 2 度目は辿らない（Vim 9.1 の addstate）。後戻りで読むと
    // `\3` は空だが、Vim 9.1 は `aabc`（`:s` で実測・印を抜いた形は空）。
    constexpr std::string_view revisited = "\\(\\zs\\(\\|[^a]\\{,0}[ab]\\{-2,}\\)\\{-1}\\)\\{-1}"
                                           "\\zs\\%(\\(\\ze.*\\)\\{-1,1}\\zs\\)\\{}";
    expect(captured_text(revisited, "aabc", 3) == std::optional<std::string>{"aabc"} &&
               captured_text(revisited, "aabc", 0) == std::optional<std::string>{""},
           "a \\zs reached twice at one position is not followed again, like Vim");
}

[[nodiscard]] bool matches_from(std::string_view text, std::string_view pattern, std::size_t at,
                                std::optional<std::pair<std::size_t, std::size_t>> expected);

// 当たりの範囲を使う所（塗り・`gn` の当たりの終わり）が置き直した範囲を読む。
void verify_vim_pattern_bound_readers()
{
    const auto spans = [](std::string_view line, std::string_view pattern)
    {
        const auto parsed =
            VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
        std::vector<std::pair<std::size_t, std::size_t>> found;
        for (const auto &match : core::vim_line_matches(line, parsed.value()))
        {
            found.emplace_back(match.begin.value, match.end.value);
        }
        return found;
    };
    using Spans = std::vector<std::pair<std::size_t, std::size_t>>;
    expect(spans("foobar foobar", "foo\\zsbar") == Spans{{3, 6}, {10, 13}} &&
               spans("foobar foobar", "foo\\zebar") == Spans{{0, 3}, {7, 10}} &&
               spans("aaa", "a\\zs") == Spans{{1, 1}, {3, 3}} &&
               spans("ab", "\\zs") == Spans{{0, 0}, {1, 1}},
           "the painted matches are the placed ranges, counted like n");
    using Span = std::pair<std::size_t, std::size_t>;
    expect(matches_from("foobar foobar", "foo\\zsbar", 3, Span{3, 6}) &&
               matches_from("foobar foobar", "foo\\zsbar", 0, Span{3, 6}) &&
               matches_from("foobar foobar", "foo\\zsbar", 4, Span{10, 13}) &&
               matches_from("xx\nfoobar", "foo\\zsbar", 3, Span{6, 9}) &&
               matches_from("foobar", "foo\\zsbar", 4, std::nullopt),
           "the match from a position compares the placed start, not where matching began");
}

// `\zs` `\ze` の直後の `*` `\+` `\{` は E888（Vim 9.1 の文言）。
void verify_vim_pattern_bound_failures()
{
    expect(rejects("a\\zs*", VimPatternFailure::repeated_match_begin) &&
               rejects("\\zs*a", VimPatternFailure::repeated_match_begin) &&
               rejects("a\\zs\\+", VimPatternFailure::repeated_match_begin) &&
               rejects("a\\zs\\{2}", VimPatternFailure::repeated_match_begin) &&
               rejects("a\\ze*", VimPatternFailure::repeated_match_end) &&
               rejects("a\\ze\\{-}", VimPatternFailure::repeated_match_end) &&
               rejects("a\\zs\\=\\=b", VimPatternFailure::multi_after_multi) &&
               rejects("a\\zs\\=*", VimPatternFailure::multi_after_multi) &&
               rejects("a\\zxb", VimPatternFailure::escape) &&
               rejects("a\\z", VimPatternFailure::escape),
           "a multi after \\zs or \\ze is E888 and another \\z stays unsupported");
    const auto backward =
        VimPattern::parse("a\\zs\\?", VimSearchDirection::backward, VimPatternCase::sensitive);
    const auto separated = backward.has_value() ? backward.value().matched("xa?", 0)
                                                : std::optional<core::VimPatternMatch>{};
    expect(separated.has_value() && separated.value().begin == 2 && separated.value().end == 3,
           "in a ? search \\? after \\zs is the separator character");
    Editing marked;
    open_vim_document(marked, "foobar foobar");
    EditorController &controller = marked.controller();
    vim_replay(controller, "/o\\zs*<CR>");
    expect(message_is(controller.frame(), "E888: (NFA regexp) cannot repeat \\zs") &&
               caret_at(controller.frame(), 1, 1),
           "the notice is Vim's E888 and the caret stays");
    vim_replay(controller, "/o\\ze\\+<CR>");
    expect(message_is(controller.frame(), "E888: (NFA regexp) cannot repeat \\ze"),
           "and it names \\ze");
    vim_replay(controller, "/foo\\zsbar<CR>");
    expect(caret_at(controller.frame(), 1, 4), "a search with \\zs lands on the placed start");
    // 通常モードの Ctrl+F / Ctrl+H は `\` を逃がすので `\zs` は届かない（決定 10）。
    const auto typed =
        VimPattern::parse(nenenib::core::literal_pattern("foo\\zsbar", VimSearchDirection::forward),
                          VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(typed.has_value() && !typed.value().bounded() &&
               typed.value().matched("foo\\zsbar", 0).has_value(),
           "the find box escapes a backslash so \\zs is never reached");
}

// 決定 1 の入力行と取消。入力中に本文は変わらず、Esc と空の Backspace で取消になる。
void verify_vim_search_input()
{
    Editing editing;
    open_vim_document(editing, "alpha beta gamma");
    EditorController &controller = editing.controller();
    vim_replay(controller, "2l/fo");
    const auto typing = controller.frame();
    expect(typing.command_line.has_value() &&
               typing.command_line.value().prompt == nenenib::core::InputLinePrompt::search_forward,
           "the search input line is drawn with its own prompt");
    const auto shown = typing.command_line.value_or(nenenib::core::InputLineView{});
    expect(shown.text == "fo" && shown.completions.empty(),
           "the typed pattern is in the input line and there are no completions");
    expect(vim_body(typing) == "alpha beta gamma" && caret_at(typing, 1, 3),
           "typing a pattern changes neither the body nor the caret");
    vim_replay(controller, "<Esc>");
    expect(!controller.frame().command_line.has_value() && caret_at(controller.frame(), 1, 3),
           "Esc closes the input line without searching");
    expect(!controller.vim_state().last_search.has_value(), "a cancelled search is not remembered");
    vim_replay(controller, "/<BS>");
    expect(!controller.frame().command_line.has_value() && caret_at(controller.frame(), 1, 3),
           "Backspace on an empty input line cancels too");
    vim_replay(controller, "d/<Esc>x");
    expect(vim_body(controller.frame()) == "alha beta gamma",
           "a cancelled search drops the pending operator and the next key acts alone");
    Editing backwards;
    open_vim_document(backwards, "alpha beta gamma");
    EditorController &second = backwards.controller();
    vim_replay(second, "?al");
    expect(second.frame().command_line.value_or(nenenib::core::InputLineView{}).prompt ==
               nenenib::core::InputLinePrompt::search_backward,
           "the backward search has the other prompt");
}

// 決定 3 の `.`。検索は鍵 1 つとして記録に乗るので、追加の仕掛けは要らない（ADR 0030）。
void verify_vim_search_dot()
{
    Editing operated;
    open_vim_document(operated, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &first = operated.controller();
    vim_replay(first, "d/bbb<CR>j0.");
    expect(vim_body(first.frame()) == "ccc aaa\nddd aaa eee" && register_is(first, "bbb\n", "V"),
           ". replays the search as one key");
    Editing starred;
    open_vim_document(starred, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &second = starred.controller();
    vim_replay(second, "*dn.");
    expect(vim_body(second.frame()) == "aaa eee" && register_is(second, "aaa bbb\nccc ", "v"),
           ". replays an operator over n");
    Editing pending;
    open_vim_document(pending, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &third = pending.controller();
    vim_replay(third, "d*.");
    expect(vim_body(third.frame()) == "aaa eee" && register_is(third, "aaa\nddd ", "v"),
           ". replays the star as the key it is");
    Editing plain;
    open_vim_document(plain, "aaa bbb\nccc aaa\nddd aaa eee");
    EditorController &fourth = plain.controller();
    vim_replay(fourth, "x/aaa<CR>.");
    expect(vim_body(fourth.frame()) == "aa bbb\nccc aa\nddd aaa eee",
           "a plain search is a move, so . still replays the last change");
}

void verify_vim_search_fixtures()
{
    // 検索の 517 件（区切りと足しの 203 件・#2469 と大小の 30 件・#1041 と結合文字の 16 件・#1138
    // と結合文字の大小の 13 件・#1147 と始まりの 18 件・#1146 と空の範囲のオペレータの 29 件・#1344
    // と基底の無い結合文字の 29 件・ #1506 と行末の幅の無い当たりの 44 件・#1606
    // を含む）と、鍵の分類の表・次キー待ちを共有する 境界の代表（`.`・r・ f/t・gg）。
    constexpr std::array<std::string_view, 6> boundaries{
        "replace-char-one",    "replace-char-count", "char-search-f-count",
        "char-search-t-first", "line-jump-gg-count", "dot-remove-word"};
    std::size_t selected = 0;
    for (const VimFixture &fixture : nenenib::tests::vim_fixture_table())
    {
        if (fixture.name.starts_with("search-") ||
            std::ranges::find(boundaries, fixture.name) != boundaries.end())
        {
            verify_vim_fixture(fixture);
            ++selected;
        }
    }
    expect(selected == 523, "the scope replays 517 search fixtures and 6 shared boundaries");
}

// 次の一致を求める 1 本の経路（ADR 0041 の決定 1）。確定の検索の鍵と incsearch の preview が
// 同じ関数を呼ぶので、位置は行と桁（桁は文字で 1 から）で返り、回数と折り返しもここで決まる。
[[nodiscard]] std::expected<VimSearchHit, core::VimSearchNoticeKind>
match_found(std::string_view text, std::string_view pattern, const VimMatchRequest &request)
{
    const auto buffer = TextBuffer::from_utf8(text);
    const auto parsed = VimPattern::parse(pattern, request.direction, VimPatternCase::sensitive);
    expect(buffer.has_value() && parsed.has_value(), "the matched body and pattern are valid");
    if (!buffer.has_value() || !parsed.has_value())
    {
        return std::unexpected(core::VimSearchNoticeKind::pattern_not_found);
    }
    return vim_find_match(buffer.value(), parsed.value(), request);
}

[[nodiscard]] TextPosition at_position(std::size_t line, std::size_t column)
{
    return TextPosition{LineNumber{line}, Column{column}};
}

void expect_match(const std::expected<VimSearchHit, core::VimSearchNoticeKind> &hit,
                  TextPosition expected, bool wrapped, const char *what)
{
    expect(hit.has_value() && hit.value().position == expected, what);
    expect(hit.has_value() && hit.value().wrapped == wrapped, what);
}

void expect_no_match(const std::expected<VimSearchHit, core::VimSearchNoticeKind> &hit,
                     const char *what)
{
    expect(!hit.has_value() && hit.error() == core::VimSearchNoticeKind::pattern_not_found, what);
}

void verify_vim_find_match()
{
    using enum VimSearchDirection;
    const std::string_view body = "alpha beta\nbeta gamma\ndelta beta";
    const std::string_view kana = "\xe3\x81\x82\xe3\x81\x84 \xe3\x81\x8b\n\xe6\xbc\xa2";
    expect_match(match_found(body, "beta", {at_position(1, 1), forward, 1}), at_position(1, 7),
                 false, "forward finds the first match after the caret");
    expect_match(match_found(body, "beta", {at_position(1, 7), forward, 1}), at_position(2, 1),
                 false, "a match under the caret is skipped and the next line is found");
    expect_match(match_found("xa xa", "xa", {at_position(1, 1), forward, 1}), at_position(1, 4),
                 false, "the next match on the same line");
    expect_match(match_found(body, "beta", {at_position(3, 7), backward, 1}), at_position(2, 1),
                 false, "backward finds the last match before the caret");
    expect_match(match_found(body, "beta", {at_position(3, 10), backward, 1}), at_position(3, 7),
                 false, "backward stays on the line when a match is before the caret");
    expect_match(match_found(body, "alpha", {at_position(3, 7), forward, 1}), at_position(1, 1),
                 true, "forward wraps from the bottom to the top");
    expect_match(match_found(body, "gamma", {at_position(1, 1), backward, 1}), at_position(2, 6),
                 true, "backward wraps from the top to the bottom");
    expect_match(match_found("solo word", "solo", {at_position(1, 1), forward, 1}),
                 at_position(1, 1), true, "the only match is reached again by wrapping");
    expect_match(match_found(body, "beta", {at_position(1, 1), forward, 2}), at_position(2, 1),
                 false, "a count of two moves twice");
    expect_match(match_found(body, "beta", {at_position(1, 1), forward, 3}), at_position(3, 7),
                 false, "a count of three reaches the last line");
    expect_match(match_found(body, "beta", {at_position(1, 1), forward, 4}), at_position(1, 7),
                 true, "a count that passes the end wraps and says so");
    expect_match(match_found(body, "beta", {at_position(3, 7), backward, 2}), at_position(1, 7),
                 false, "a backward count of two moves twice");
    expect_match(match_found("solo word", "solo", {at_position(1, 1), forward, 2}),
                 at_position(1, 1), true, "a count keeps wrapping back to the only match");
    // 巨大な回数は折り返しの繰り返しを飛ばして、同じ当たりへ着く（Issue #1334・固まらない）。
    expect_match(match_found(body, "beta", {at_position(1, 1), forward, 999999999}),
                 at_position(3, 7), true, "a count of 999999999 lands on its match in the cycle");
    expect_match(match_found(body, "beta", {at_position(3, 7), backward, 999999998}),
                 at_position(1, 7), true, "a huge backward count lands on its match in the cycle");
    expect_match(match_found("solo word", "solo", {at_position(1, 1), forward, 999999999}),
                 at_position(1, 1), true, "a huge count on the only match stays on it");
    expect_match(match_found(kana, "\xe3\x81\x8b", {at_position(1, 1), forward, 1}),
                 at_position(1, 4), false, "the column counts characters, not bytes");
    expect_match(match_found(kana, "\xe6\xbc\xa2", {at_position(1, 4), forward, 1}),
                 at_position(2, 1), false, "a multibyte match on the next line");
    expect_match(match_found("alpha\r\nbeta", "beta", {at_position(1, 1), forward, 1}),
                 at_position(2, 1), false, "CRLF lines are searched by their content");
    expect_no_match(match_found(body, "zzz", {at_position(1, 1), forward, 1}),
                    "a pattern that is not there is pattern_not_found");
    expect_no_match(match_found(body, "zzz", {at_position(1, 1), backward, 3}),
                    "a count does not hide a missing pattern");
    expect_no_match(match_found(body, "three.four", {at_position(1, 1), forward, 1}),
                    "a match never crosses a line");
    expect_no_match(match_found("", "a", {at_position(1, 1), forward, 1}),
                    "an empty body has no match");
    expect_no_match(match_found("", "a", {at_position(1, 1), backward, 2}),
                    "an empty body has no match backwards either");
}

// ---------------------------------------------------------------- piece をまたぐ検索（#583）

// 本文を読んでから insert で割る。行が piece をまたぐ形を作る（edits は前から順に当てる）。
[[nodiscard]] TextBuffer
pieced(std::string_view text, std::initializer_list<std::pair<std::size_t, std::string_view>> edits)
{
    const auto read = TextBuffer::from_utf8(text);
    expect(read.has_value(), "the pieced body is valid");
    TextBuffer buffer = read.has_value() ? read.value() : TextBuffer::empty();
    for (const auto &[at, inserted] : edits)
    {
        buffer = buffer.insert(Offset{at}, inserted);
    }
    return buffer;
}

[[nodiscard]] std::expected<VimSearchHit, core::VimSearchNoticeKind>
pieced_found(const TextBuffer &buffer, std::string_view pattern, const VimMatchRequest &request)
{
    const auto parsed = VimPattern::parse(pattern, request.direction, VimPatternCase::sensitive);
    expect(parsed.has_value(), "the pieced pattern is valid");
    if (!parsed.has_value())
    {
        return std::unexpected(core::VimSearchNoticeKind::pattern_not_found);
    }
    return vim_find_match(buffer, parsed.value(), request);
}

// 行が piece をまたぐ当たりと、piece の端をまたぐ literal の当たり。
void verify_vim_search_piece_lines()
{
    using enum VimSearchDirection;
    // 2 行目 "gaXYmma delta" は "alpha beta\nga" "XY" "mma delta\nomega" の 3 片にまたがる。
    const TextBuffer split = pieced("alpha beta\ngamma delta\nomega", {{13, "XY"}});
    expect(split.piece_count() == 3 && split.line_count() == 3, "the line spans three pieces");
    expect_match(pieced_found(split, "aXYm", {at_position(1, 1), forward, 1}), at_position(2, 2),
                 false, "a literal across both edges of the inserted piece");
    expect_match(pieced_found(split, "XYmma", {at_position(1, 1), forward, 1}), at_position(2, 3),
                 false, "a literal that starts in the inserted piece");
    expect_match(pieced_found(split, "a.Ym", {at_position(1, 1), forward, 1}), at_position(2, 2),
                 false, "a pattern with magic across the pieces");
    expect_match(pieced_found(split, "aXY", {at_position(2, 6), forward, 1}), at_position(2, 2),
                 true, "the only match before the caret on a split line is found by wrapping");
    expect_match(pieced_found(split, "XYm", {at_position(1, 1), backward, 1}), at_position(2, 3),
                 true, "a backward search wraps to a match across the pieces");
    expect_match(pieced_found(split, "delta", {at_position(3, 3), backward, 1}), at_position(2, 9),
                 false, "a backward search reaches the split line");
    // "abc\ndef" ＋ 末尾の "ghi": 当たりがちょうど piece の端をまたぐ。
    const TextBuffer edge = pieced("abc\ndef", {{7, "ghi"}});
    expect_match(pieced_found(edge, "fg", {at_position(1, 1), forward, 1}), at_position(2, 3),
                 false, "a literal exactly across the edge of two pieces");
    expect_match(pieced_found(edge, "fg", {at_position(1, 1), backward, 1}), at_position(2, 3),
                 true, "the same literal backwards by wrapping");
    // 1 バイトの piece は literal 長 −1 より短く、当たりは 3 片にまたがる。
    const TextBuffer narrow = pieced("abc\ndef", {{5, "X"}});
    expect(narrow.piece_count() == 3, "a one-byte piece in the middle of the line");
    expect_match(pieced_found(narrow, "dXe", {at_position(1, 1), forward, 1}), at_position(2, 1),
                 false, "a literal across a piece shorter than itself");
    expect_match(pieced_found(narrow, "dXe", {at_position(1, 2), backward, 1}), at_position(2, 1),
                 true, "and backwards across the same pieces");
    expect_no_match(pieced_found(narrow, "dXf", {at_position(1, 1), forward, 1}),
                    "the edge window does not invent a match");
}

// 後ろ向きの折り返しと、literal の候補の絞り込みが当たりを落とさないこと。
void verify_vim_search_piece_candidates()
{
    using enum VimSearchDirection;
    // "x\naaa" の 2 行目は "aa" と "a" の 2 片。後ろ向きの /aa は行頭から数えた 0 桁目に着く
    // （rfind の 1 桁目ではない）。
    const TextBuffer overlap = pieced("x\naa", {{4, "a"}});
    expect_match(pieced_found(overlap, "aa", {at_position(1, 1), backward, 1}), at_position(2, 1),
                 true, "a backward literal keeps the count from the head of the line");
    expect_match(pieced_found(overlap, "aa", {at_position(1, 1), forward, 1}), at_position(2, 1),
                 false, "and forwards it lands on the same match");
    // CRLF の本文を割った行。行の内容は CR の前まで。
    const TextBuffer crlf = pieced("ab\r\ncd\r\nef", {{5, "Z"}});
    expect_match(pieced_found(crlf, "Zd", {at_position(1, 1), forward, 1}), at_position(2, 2),
                 false, "a literal on a split CRLF line");
    expect_match(pieced_found(crlf, "d$", {at_position(1, 1), forward, 1}), at_position(2, 3),
                 false, "the dollar on a split CRLF line sits before the carriage return");
    // 多バイトの literal が piece の端をまたぐ（"あ" "う" "い" の 3 片）。
    const TextBuffer kana = pieced("\xe3\x81\x82\xe3\x81\x84", {{3, "\xe3\x81\x86"}});
    expect_match(pieced_found(kana, "\xe3\x81\x86\xe3\x81\x84", {at_position(1, 1), forward, 1}),
                 at_position(1, 2), false, "a multibyte literal across the pieces");
    expect_match(pieced_found(kana, "\xe3\x81\x82\xe3\x81\x86", {at_position(1, 3), backward, 1}),
                 at_position(1, 1), false, "and backwards");
    // 同じ行に 2 つの候補があり、前向きは起点の後ろ、後ろ向きは起点の前を取る。
    const TextBuffer twice = pieced("ab ab\nab", {{3, "Q"}});
    expect_match(pieced_found(twice, "ab", {at_position(1, 1), forward, 1}), at_position(1, 5),
                 false, "the second candidate on the caret line");
    expect_match(pieced_found(twice, "ab", {at_position(2, 1), backward, 1}), at_position(1, 5),
                 false, "the last candidate on the previous line");
    expect_match(pieced_found(twice, "ab", {at_position(2, 1), forward, 2}), at_position(1, 5),
                 true, "a count that wraps keeps going on the split line");
}

[[nodiscard]] bool same_hit(const std::expected<VimSearchHit, core::VimSearchNoticeKind> &left,
                            const std::expected<VimSearchHit, core::VimSearchNoticeKind> &right)
{
    if (!left.has_value() || !right.has_value())
    {
        return left.has_value() == right.has_value();
    }
    return left.value().position == right.value().position &&
           left.value().wrapped == right.value().wrapped;
}

// 多くの小さな piece に割った本文と 1 片の本文で、全ての起点と両方の向きの答えが同じ。
void verify_vim_search_piece_equivalence()
{
    using enum VimSearchDirection;
    const TextBuffer many = pieced(
        "ab\nbab\n\naba\nb", {{1, "a"}, {5, "b"}, {9, "\n"}, {12, "ab"}, {16, "b"}, {3, "x"}});
    const auto whole = TextBuffer::from_utf8(many.text());
    expect(whole.has_value() && whole.value().piece_count() == 1 && many.piece_count() > 3,
           "the same body in many pieces and in one");
    if (!whole.has_value())
    {
        return;
    }
    constexpr std::array<std::string_view, 8> patterns{"ab", "b",  "a.b", "aba",
                                                       "^a", "b$", "bab", "ba*"};
    bool same = true;
    for (const std::string_view pattern : patterns)
    {
        for (std::size_t at = 0; at <= 2 * many.size_bytes() + 1; ++at)
        {
            const VimMatchRequest request{many.position_of(Offset{at / 2}),
                                          at % 2 == 0 ? forward : backward, 1};
            same = same && same_hit(pieced_found(many, pattern, request),
                                    pieced_found(whole.value(), pattern, request));
        }
    }
    expect(same, "the pieces never change where a search lands");
}

void verify_vim_search_empty_lines()
{
    using enum VimSearchDirection;
    expect_match(match_found("", "^", {at_position(1, 1), forward, 1}), at_position(1, 1), true,
                 "an empty line still has its anchored match when searching forward");
    expect_match(match_found("", "$", {at_position(1, 1), backward, 1}), at_position(1, 1), true,
                 "an empty line still has its anchored match when searching backward");
    expect_match(match_found("a\n\nb", "^", {at_position(1, 1), forward, 1}), at_position(2, 1),
                 false, "forward search reaches the empty line without wrapping");
    expect_match(match_found("a\n\nb", "^", {at_position(3, 1), backward, 1}), at_position(2, 1),
                 false, "backward search reaches the empty line without wrapping");
    expect_match(match_found("a\n\nb", "^", {at_position(1, 1), forward, 2}), at_position(3, 1),
                 false, "a forward count continues after an empty-line match");
    expect_match(match_found("a\n\nb", "^", {at_position(3, 1), backward, 2}), at_position(1, 1),
                 false, "a backward count continues after an empty-line match");
}

// `:set incsearch` / `:set noincsearch`（ADR 0041 の決定 6）。hlsearch と同じ経路で評価し、
// 設定にも強調にも触れない。既定は on で、Vim の鍵を食べ終えても持ち越す。
void verify_ex_incsearch_commands()
{
    const auto settings = core::default_editor_settings();
    const auto on = core::evaluate_ex("set incsearch", settings, Appearance::dark);
    expect(on.has_value() && on.value().incsearch == std::optional<bool>{true} &&
               !on.value().settings.has_value() && !on.value().highlight.has_value() &&
               on.value().message.text() == "incsearch=on",
           ":set incsearch turns the preview on without touching the settings");
    const auto off = core::evaluate_ex("set noincsearch", settings, Appearance::dark);
    expect(off.has_value() && off.value().incsearch == std::optional<bool>{false} &&
               off.value().message.text() == "incsearch=off",
           ":set noincsearch turns it off");
    const auto again = core::evaluate_ex("set incsearch", settings, Appearance::dark);
    expect(again.has_value() && again.value().incsearch == std::optional<bool>{true},
           ":set incsearch turns it back on");
    const auto typo = core::evaluate_ex("set incserch", settings, Appearance::dark);
    expect(!typo.has_value() &&
               typo.error() == core::ExEvaluationFailure{core::ExFailure::unknown_option},
           "a misspelled option is the existing unknown option failure");
    const auto theme = core::evaluate_ex("colorscheme dracula", settings, Appearance::dark);
    expect(theme.has_value() && !theme.value().incsearch.has_value(),
           "commands that are not about incsearch leave it alone");
    const auto completions = core::command_completions("set noinc");
    expect(completions.size() == 1 && completions.front() == "set noincsearch",
           "the option is offered as a completion");
    auto state =
        nenenib::core::vim_resting_state(VimRegister{std::string{}, VimRegisterKind::characters});
    expect(state.incsearch, "incsearch is on by default");
    state.incsearch = false;
    const auto rested = nenenib::core::vim_resting_from(
        state, VimRegister{std::string{}, VimRegisterKind::characters});
    expect(!rested.incsearch, "a finished key keeps incsearch as it was");
}
// 再生の中の `<Esc>` は確定する（Vim の c_<Esc>）が履歴に足さない。再生の中でも Enter の確定は
// 足す（#725 のレビュー I-2）。
void verify_replayed_escape_history()
{
    using nenenib::core::CommandEdit;
    Editing editing;
    open_vim_document(editing, "one ab cd");
    EditorController &controller = editing.controller();
    applied(controller, nenenib::application::StoreVimRegister{
                            'a', VimRegister{"/ab\x1b", VimRegisterKind::characters}});
    applied(controller, nenenib::application::StoreVimRegister{
                            'b', VimRegister{"/cd\r", VimRegisterKind::characters}});
    vim_replay(controller, "@a@b/");
    auto frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "cd",
           "a replayed Enter remembers the pattern");
    frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "cd",
           "a pattern confirmed by a replayed Esc is not remembered");
    vim_replay(controller, "<Esc>");
}

// 検索の行の履歴（#725・ADR 0022 決定 2 の追補）。Enter で足し、Esc は足さない。`/` と `?` で
// 1 本、`:` とは別。接頭辞で歩き、末尾の次は歩きを始めたときの入力に戻る。
void verify_vim_search_history()
{
    using nenenib::core::CommandEdit;
    Editing editing;
    open_vim_document(editing, "alpha beta gamma beta");
    EditorController &controller = editing.controller();
    vim_replay(controller, "/beta<CR>?gam<CR>/alp<Esc>");
    vim_replay(controller, "/b");
    auto frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "beta",
           "Up on the search line recalls the newest pattern with the typed prefix");
    frame = controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_next});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "b",
           "Down past the newest returns to the typed pattern");
    vim_replay(controller, "<Esc>?");
    frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "gam",
           "the backward search shares the history and a cancelled pattern is not in it");
    frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.value_or(nenenib::core::InputLineView{}).text == "beta",
           "Up walks to older patterns");
    vim_replay(controller, "<Esc>:");
    frame =
        controller.apply_frame(nenenib::application::EditCommand{CommandEdit::history_previous});
    expect(frame.command_line.has_value() &&
               frame.command_line.value_or(nenenib::core::InputLineView{}).text.empty(),
           "the Ex line does not see the search history");
    vim_replay(controller, "<Esc>");
    verify_replayed_escape_history();
}

[[nodiscard]] std::optional<std::size_t>
cased_match(std::string_view pattern, VimPatternCase letter_case, std::string_view line)
{
    const auto parsed = VimPattern::parse(pattern, VimSearchDirection::forward, letter_case);
    expect(parsed.has_value(), "the case pattern is inside the supported subset");
    const auto match = parsed.value().matched(line, 0);
    return match.has_value() ? std::optional<std::size_t>{match.value().begin} : std::nullopt;
}

// 大小の旗（#1041）。旗は parse の引数 1 つで、`\c` `\C` が旗より強く `\c` が勝つ。smart は
// `\` に続く文字を数えず、`[...]` の中の大文字は数える。`\w` などの集合は畳まない。
void verify_vim_pattern_case()
{
    using Case = VimPatternCase;
    expect(cased_match("abc", Case::sensitive, "ABC abc") == std::optional<std::size_t>{4} &&
               cased_match("abc", Case::ignore, "ABC abc") == std::optional<std::size_t>{0} &&
               cased_match("ABC", Case::ignore, "x abc") == std::optional<std::size_t>{2},
           "ignore folds both the pattern and the line");
    expect(cased_match("abc", Case::smart, "ABC abc") == std::optional<std::size_t>{0} &&
               cased_match("Abc", Case::smart, "ABC abc Abc") == std::optional<std::size_t>{8},
           "smart ignores the case only while the pattern has no capital");
    expect(cased_match("\\cabc", Case::sensitive, "ABC") == std::optional<std::size_t>{0} &&
               cased_match("abc\\c", Case::sensitive, "ABC") == std::optional<std::size_t>{0} &&
               cased_match("\\Cabc", Case::ignore, "ABC abc") == std::optional<std::size_t>{4} &&
               cased_match("\\C\\cabc", Case::sensitive, "ABC") == std::optional<std::size_t>{0} &&
               cased_match("\\Cabc", Case::smart, "ABC abc") == std::optional<std::size_t>{4},
           "the pattern switches win over the flag and the ignoring one wins over the other");
    expect(cased_match("\\Sbc", Case::smart, "xyz ABC") == std::optional<std::size_t>{4} &&
               cased_match("[B]x", Case::smart, "bx Bx") == std::optional<std::size_t>{3},
           "smart skips escaped letters and counts a capital in a set");
    expect(cased_match("[a-c]x", Case::ignore, "zz Bx") == std::optional<std::size_t>{3} &&
               cased_match("[^a]x", Case::ignore, "Ax bx") == std::optional<std::size_t>{3} &&
               cased_match("[A-C]x", Case::ignore, "zz bx") == std::optional<std::size_t>{3},
           "a bracket set folds and a negated one leaves the folded letter out");
    expect(cased_match("\\w", Case::ignore, "\u0131a") == std::optional<std::size_t>{2} &&
               cased_match("\\W", Case::ignore, "Aa-") == std::optional<std::size_t>{2},
           "the escaped classes do not fold");
    expect(cased_match("\u00e9", Case::ignore, "x \u00c9") == std::optional<std::size_t>{2} &&
               cased_match("\u03c3", Case::ignore, "\u03a3\u03c2") ==
                   std::optional<std::size_t>{0} &&
               cased_match("\u03c2", Case::ignore, "x\u03c3") == std::optional<std::size_t>{1} &&
               cased_match("\u00c9", Case::smart, "\u00e9 \u00c9") == std::optional<std::size_t>{3},
           "a letter outside ASCII folds and counts as a capital for smartcase");
    expect(!cased_match("i", Case::ignore, "\u0130\u0131").has_value(),
           "the Turkish dotted and dotless i do not fold to i");
    const auto literal = [](std::string_view pattern, VimPatternCase letter_case)
    {
        return VimPattern::parse(pattern, VimSearchDirection::forward, letter_case)
            .value()
            .literal_bytes();
    };
    expect(literal("abc", Case::sensitive) == std::optional<std::string>{"abc"} &&
               !literal("abc", Case::ignore).has_value() &&
               literal("Abc", Case::smart) == std::optional<std::string>{"Abc"} &&
               literal("12-3", Case::ignore) == std::optional<std::string>{"12-3"},
           "a folding pattern with letters has no byte literal to narrow lines");
}

// 結合文字を伴う文字は大小を畳まずに比べる（#1147・Vim 9.1 の NFA_COMPOSING・実測）。`:set ic` の
// `/é`（e + U+0301）は `É` に当たらず（Vim は E486）、前後の英字と `[e]` の集合は今どおり畳む
// （`[e]` の直後の結合文字は Vim が読み飛ばす・#1146）。
// 反復のある道（VimPatternEvaluation）も同じ consumes を通る。
void verify_vim_pattern_composing_case()
{
    using Case = VimPatternCase;
    expect(!cased_match("e\u0301", Case::ignore, "x E\u0301").has_value() &&
               !cased_match("E\u0301", Case::ignore, "x e\u0301").has_value() &&
               !cased_match("x*e\u0301", Case::ignore, "E\u0301").has_value(),
           "a letter with a composing mark keeps its case under ignorecase");
    expect(cased_match("e\u0301", Case::ignore, "E\u0301 e\u0301") ==
                   std::optional<std::size_t>{4} &&
               cased_match("xe\u0301", Case::ignore, "XE\u0301 Xe\u0301") ==
                   std::optional<std::size_t>{5} &&
               cased_match("e\u0301x", Case::ignore, "e\u0301X") == std::optional<std::size_t>{0} &&
               cased_match("[e]\u0301", Case::ignore, "E\u0301") == std::optional<std::size_t>{0} &&
               cased_match("\u00e9", Case::ignore, "\u00c9") == std::optional<std::size_t>{0},
           "the letters around it, a set and a precomposed letter still fold");
    // 閉じ大括弧の直後の結合文字は集合と 1 文字として読み飛ばされる（Vim の MB_PTR_ADV・#1146）。
    expect(
        cased_match("[e]\u0302y", Case::sensitive, "x e\u0301y") == std::optional<std::size_t>{2} &&
            cased_match("[e]\u0301", Case::sensitive, "x e y") == std::optional<std::size_t>{2} &&
            cased_match("[e]\u0301*y", Case::sensitive, "x y") == std::optional<std::size_t>{2},
        "the composing marks right after a set are skipped with its closing bracket");
}

// ---------------------------------------------------------------- `gn` `gN`（#1617）

// vim_search_object の答えを (anchor, caret) のバイト位置で読む。当たりが無ければ値が無い。
[[nodiscard]] std::optional<std::pair<std::size_t, std::size_t>>
searched_object(std::string_view text, std::string_view pattern,
                const core::VimSearchObjectRequest &request)
{
    const auto buffer = TextBuffer::from_utf8(text);
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(buffer.has_value() && parsed.has_value(), "the searched body and pattern are valid");
    if (!buffer.has_value() || !parsed.has_value())
    {
        return std::nullopt;
    }
    const auto selected = core::vim_search_object(buffer.value(), parsed.value(), request);
    if (!selected.has_value())
    {
        return std::nullopt;
    }
    return std::pair{selected.value().anchor.value, selected.value().caret.value};
}

// NORMAL とオペレータ待ちの問い（キャレットから）。
[[nodiscard]] core::VimSearchObjectRequest at_caret(std::size_t caret, VimSearchDirection direction,
                                                    std::size_t count = 1)
{
    return core::VimSearchObjectRequest{core::collapsed_at(Offset{caret}),
                                        core::VimSearchObjectFrom::caret, direction, count, true};
}

// VISUAL の問い（今の選択を広げる）。
[[nodiscard]] core::VimSearchObjectRequest in_visual(std::size_t anchor, std::size_t caret,
                                                     VimSearchDirection direction)
{
    return core::VimSearchObjectRequest{core::Selection{Offset{anchor}, Offset{caret}},
                                        core::VimSearchObjectFrom::selection, direction, 1, true};
}

[[nodiscard]] bool selects(std::optional<std::pair<std::size_t, std::size_t>> selected,
                           std::size_t anchor, std::size_t caret)
{
    return selected == std::optional{std::pair{anchor, caret}};
}

// 期待値は Vim 9.1 の `-es -u NONE` の実測（`'<` `'>` とカーソル）。fixture の `gn-` が同じ形を
// 本物の鍵の道で守り、ここは範囲の 1 本を直接問う。
// `g Ctrl-g` は表示だけで後ろの鍵が効く（#1617 のレビュー M1・Vim 9.1 の実測）。fixture の記法の表
// に `<C-g>` を足すと eng/vim-oracle.py が変わり、折り返す窓の fixture 402 件が記録する共有の
// digest が変わって全件の再測定になるので、生の 0x07 の鍵で `:normal!`
// の意味（失敗で残りを捨てる）に流す。
[[nodiscard]] std::string display_keys_body(std::string_view keys)
{
    Editing editing;
    open_vim_document(editing, "abc def\nghi jkl");
    EditorController &controller = editing.controller();
    vim_normal(controller, keys);
    return whole_vim_body(controller);
}

void verify_vim_display_control_g()
{
    expect(display_keys_body("g\x07x") == "bc def\nghi jkl" &&
               display_keys_body("3g\x07x") == "bc def\nghi jkl",
           "g control-g shows nothing and the key after it works");
    expect(display_keys_body("dg\x07x") == "bc def\nghi jkl" &&
               display_keys_body("cg\x07X<Esc>") == "Xabc def\nghi jkl",
           "after an operator g control-g is an empty range at the caret");
    expect(display_keys_body("vlg\x07"
                             "d") == "c def\nghi jkl",
           "in VISUAL g control-g keeps the selection");
}

void verify_vim_search_object()
{
    constexpr std::string_view three = "foo bar foo bar foo";
    const auto forward = VimSearchDirection::forward;
    const auto backward = VimSearchDirection::backward;
    expect(selects(searched_object(three, "foo", at_caret(0, forward)), 0, 2) &&
               selects(searched_object(three, "foo", at_caret(2, forward)), 0, 2) &&
               selects(searched_object(three, "foo", at_caret(3, forward)), 8, 10) &&
               selects(searched_object(three, "foo", at_caret(18, forward)), 16, 18),
           "gn selects the match under the caret, its last character included, or the next one");
    expect(selects(searched_object(three, "foo", at_caret(0, backward)), 2, 0) &&
               selects(searched_object(three, "foo", at_caret(3, backward)), 2, 0) &&
               selects(searched_object(three, "foo", at_caret(18, backward)), 18, 16),
           "gN selects the match under the caret or the one before, with the caret at its start");
    expect(selects(searched_object(three, "foo", at_caret(0, forward, 4)), 0, 2) &&
               selects(searched_object("c c c", "c", at_caret(0, forward, 999'999)), 4, 4) &&
               selects(searched_object("c c c", "c", at_caret(4, backward, 999'999)), 0, 0),
           "a count wraps around the text and a huge count does not walk every lap");
    expect(selects(searched_object("abc\ndef", "$", at_caret(0, forward)), 3, 3) &&
               selects(searched_object("abc\ndef", "$", at_caret(4, forward)), 7, 7) &&
               selects(searched_object("axb axb", "x*", at_caret(0, forward)), 0, 0) &&
               selects(searched_object("xab xab", "x*", at_caret(0, forward)), 0, 0),
           "a zero-width match is one position, on the line end for a dollar");
    expect(selects(searched_object("あいう いう", "いう", at_caret(6, forward)), 3, 6),
           "the caret lands on the first byte of the last character of the match");
    expect(!searched_object("abc", "x", at_caret(0, forward)).has_value(),
           "no match anywhere is not found");
    constexpr std::string_view two = "abc def abc def";
    expect(selects(searched_object(two, "def", in_visual(14, 14, forward)), 14, 4) &&
               selects(searched_object(two, "def", in_visual(14, 10, forward)), 14, 12) &&
               selects(searched_object(two, "def", in_visual(0, 0, backward)), 0, 12),
           "in VISUAL the anchor stays and the caret goes to the end or the start of the match");
    // 幅のあるパターンの途中の空の当たり（#1617 のレビュー M3・Vim の searchit の SEARCH_END は
    // 終わり − 1 < 起点の当たりを数え、起点ちょうどの空の当たりも入る）。
    expect(selects(searched_object("xab ab", "x*", at_caret(5, forward)), 0, 0) &&
               selects(searched_object("xab ab", "x*", at_caret(2, forward)), 3, 3) &&
               selects(searched_object("xx a xx", "x*", at_caret(4, forward)), 5, 6) &&
               selects(searched_object("xab xab", "x*", at_caret(1, backward)), 2, 2),
           "an empty match inside a wide pattern counts at the start and is skipped forward");
}

[[nodiscard]] bool matches_from(std::string_view text, std::string_view pattern, std::size_t at,
                                std::optional<std::pair<std::size_t, std::size_t>> expected)
{
    const auto buffer = TextBuffer::from_utf8(text);
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    if (!buffer.has_value() || !parsed.has_value())
    {
        return false;
    }
    const auto match = core::vim_match_from(buffer.value(), parsed.value(), core::Offset{at});
    if (!match.has_value() || !expected.has_value())
    {
        return match.has_value() == expected.has_value();
    }
    return match.value().begin.value == expected.value().first &&
           match.value().end.value == expected.value().second;
}

// vim_match_from（#1617 のレビュー M4）。at の行の at 以降で最も左の一致を、本文の中の位置で返す。
void verify_vim_match_from()
{
    using Span = std::pair<std::size_t, std::size_t>;
    expect(matches_from("xab ab", "x*", 0, Span{0, 1}) &&
               matches_from("xab ab", "x*", 1, Span{1, 1}) &&
               matches_from("abc\ndef", "$", 4, Span{7, 7}) &&
               matches_from("abc\ndef", "de", 4, Span{4, 6}) &&
               matches_from("abc\ndef", "ab", 1, std::nullopt),
           "the match from a position stays in its line and is the leftmost one");
}

[[nodiscard]] bool ends_by(std::string_view text, std::string_view pattern, std::size_t at,
                           std::optional<std::pair<std::size_t, std::size_t>> expected)
{
    const auto buffer = TextBuffer::from_utf8(text);
    const auto parsed =
        VimPattern::parse(pattern, VimSearchDirection::forward, VimPatternCase::sensitive);
    if (!buffer.has_value() || !parsed.has_value())
    {
        return false;
    }
    const auto match =
        core::vim_last_match_ending_by(buffer.value(), parsed.value(), core::Offset{at});
    if (!match.has_value() || !expected.has_value())
    {
        return match.has_value() == expected.has_value();
    }
    return match.value().begin.value == expected.value().first &&
           match.value().end.value == expected.value().second;
}

// vim_last_match_ending_by（#1617 のレビュー M3）。Vim の後ろ向きの SEARCH_END が起点の行で数える
// 当たり: 終わり − 1 < 起点の桁の区切りの最後。起点ちょうどの空の当たりも入る。
void verify_vim_last_match_ending_by()
{
    using Span = std::pair<std::size_t, std::size_t>;
    expect(ends_by("xab ab", "x*", 5, Span{5, 5}) && ends_by("xab ab", "x*", 1, Span{1, 1}) &&
               ends_by("xx a xx", "x*", 6, Span{4, 4}) && ends_by("xx a xx", "x*", 7, Span{5, 7}) &&
               ends_by("ab ab", "ab", 4, Span{0, 2}) && ends_by("ab ab", "ab", 1, std::nullopt) &&
               ends_by("abc\ndef", "def", 7, Span{4, 7}),
           "the last match of the line that ends by the position, an empty one there included");
}

} // namespace

namespace
{
// Vim 9.1 がパターン全体を後戻りの照合器（BT）で照合する `\{n,m}`（regexp_nfa.c の
// nfa_regpiece・V-1614 の M1）。命令の列の道ではこの量を 1 つでも含むパターンを断り、段 1 の道は
// 今どおり受ける（2026-11-13 に Vim 9.1 で 26 形を実測・BT と答えが同じ・結合文字の量を除く）。
void verify_vim_pattern_backtracking_refusals()
{
    using core::vim_quantity_backtracks;
    constexpr std::array<std::tuple<std::size_t, std::optional<std::size_t>, bool>, 14> table{{
        {0, 200, false},
        {0, 201, true},
        {1, 201, false},
        {1, 202, true},
        {199, 399, false},
        {199, 400, true},
        {200, 401, false},
        {200, 501, false},
        {300, 501, false},
        {0, 500, true},
        {0, 1, false},
        {0, 0, false},
        {0, std::nullopt, false},
        {150, std::nullopt, false},
    }};
    for (const auto &[minimum, maximum, backtracks] : table)
    {
        expect(vim_quantity_backtracks(minimum, maximum) == backtracks,
               "the BT condition is Vim's nfa_regpiece: a finite maximum, minimum below 200 and "
               "maximum above minimum + 200 or above 500");
    }
    expect(rejects("\\(\\|a\\)\\{,300}", VimPatternFailure::too_complex) &&
               rejects("\\(a*\\)\\{,201}", VimPatternFailure::too_complex) &&
               rejects("\\(a*\\)\\{199,400}", VimPatternFailure::too_complex) &&
               rejects("\\(a\\|\\)\\{-,300}b", VimPatternFailure::too_complex),
           "a multi on a group that sends Vim to BT is refused on the program route");
    expect(rejects("\\(a*\\)*x\\{,300}", VimPatternFailure::too_complex) &&
               rejects("a\\{,300}b\\|q", VimPatternFailure::too_complex) &&
               rejects("x\\{,300}\\(a\\)\\+", VimPatternFailure::too_complex),
           "a BT multi on another atom refuses the whole program pattern");
    const auto accepted = [](std::string_view text)
    {
        return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive)
            .has_value();
    };
    expect(accepted("\\(a*\\)\\{,200}") && accepted("\\(a*\\)\\{1,201}") &&
               accepted("\\(a*\\)\\{200,401}") && accepted("\\(a\\|b\\)\\{2,}") &&
               accepted("\\(a\\)\\{1365}"),
           "a multi that keeps Vim on its NFA stays on the program route");
    expect(accepted("a\\{,300}") && accepted("x\\{,1000}") && accepted("\\(a\\{,300}\\)a") &&
               accepted("\\%(abc\\)a\\{,600}"),
           "the stage 1 route keeps a BT multi (Vim's BT answers the same)");
    const auto nested = [](std::string_view text, std::size_t nesting)
    {
        return VimPattern::parse(text, VimSearchDirection::forward, VimPatternCase::sensitive,
                                 core::VimPatternLimits{.nesting = nesting})
            .has_value();
    };
    expect(nested("\\%(\\%(a\\|b\\)\\)", 2) && !nested("\\%(\\%(\\%(a\\|b\\)\\)\\)", 2) &&
               nested("\\%(\\%(\\%(ab\\)\\)\\)", 2),
           "the nesting limit is injected from VimPatternLimits and only counts compiled groups");
}

// 群の閉じに同じ位置で何度も着く形（V-1614 の §6 の変異 3・Vim 9.1 の実測）と、`\(\)` の後ろの
// `^`（`\)` の直後は文字・Vim に揃えた L2）。
void verify_vim_pattern_close_revisits()
{
    expect(captured_text("\\(\\%(\\|a\\)*\\)\\+", "aab", 1) == std::optional<std::string>{""} &&
               match_range_is("\\(\\%(\\|a\\)*\\)\\+", "aab", 0, {0, 0}),
           "a starred empty branch inside a repeated group stops at the empty match");
    expect(captured_text("\\(\\%(\\|a\\)*\\)\\+b", "aab", 1) == std::optional<std::string>{""} &&
               captured_text("\\(\\(\\|a\\)*\\)\\+b", "aab", 2) == std::optional<std::string>{""} &&
               captured_text("\\(\\%(a\\|\\)\\%(b\\|\\)\\)\\+", "abab", 1) ==
                   std::optional<std::string>{""},
           "a group closed again at the same position keeps Vim's last iteration");
    expect(
        match_range_is("\\(\\)^a", "x^a", 0, {1, 3}) &&
            !VimPattern::parse("\\(\\)^a", VimSearchDirection::forward, VimPatternCase::sensitive)
                 .value()
                 .matched("ab", 0)
                 .has_value(),
        "a caret after an empty group is a character");
    // #1605 の逃がしの読みと合わせた形（V-1614 の §7）。集合の `[\n]` は行またぎ（段 5）なので、
    // 選択の枝の中でもパターン全体が閉じた失敗になる（Vim は `x` に当たる・段 5 の後続）。
    expect(!VimPattern::parse("x\\|[\\n]", VimSearchDirection::forward, VimPatternCase::sensitive)
                   .has_value() &&
               match_range_is("\\(a\\|\\t\\)\\+", "a\t\tab", 0, {0, 4}) &&
               match_range_is("\\([\\]]\\|[\\-]\\)\\+", "]-]x", 0, {0, 3}),
           "the escapes of #1605 work inside branches and a newline set refuses the pattern");
}

// 2 つのパターンが行の文字の境のどの位置から照合しても同じ範囲に当たるか。
[[nodiscard]] bool match_alike(const VimPattern &left, const VimPattern &right,
                               std::string_view line)
{
    constexpr unsigned char lead_mask = 0xC0U;
    constexpr unsigned char continuation = 0x80U;
    for (std::size_t from = 0; from <= line.size(); ++from)
    {
        if (from < line.size() &&
            (static_cast<unsigned char>(line[from]) & lead_mask) == continuation)
        {
            continue;
        }
        const auto one = left.matched(line, from);
        const auto other = right.matched(line, from);
        if (one.has_value() != other.has_value() ||
            (one.has_value() &&
             (one.value().begin != other.value().begin || one.value().end != other.value().end)))
        {
            return false;
        }
    }
    return true;
}

// 量の写しの規則は 2 か所（原子は parse の opened_quantity・群は VimPatternCompiler）、結合文字の
// 途中の印は 2 か所（VimPatternEvaluation と VimPatternMachine）にある（ADR 0184 の段 2 の強制・
// 決定 1 で段 1 の原子の列を変えないため）。同じ量の表で、原子の量と `\%(…\)` に付けた量
// （命令の列の道）の当たりが同じことを確かめる。
// 原子 unit に量 quantity を付けた形（段 1 の道）と `\%(unit\)` に付けた形（命令の列の道）が、
// 表の全部の行で同じ範囲に当たるか。
void verify_copies_agree_for(std::string_view unit, std::string_view quantity)
{
    constexpr std::array<std::string_view, 7> lines{"",
                                                    "a",
                                                    "aab",
                                                    "xaaaab",
                                                    "baab",
                                                    "e\xcc\x81"
                                                    "e\xcc\x81"
                                                    "x",
                                                    "\xe3\x81\x84\xe3\x81\x84"
                                                    "b"};
    const std::string atom = std::string{unit} + std::string{quantity} + "b\\=";
    const std::string group = "\\%(" + std::string{unit} + "\\)" + std::string{quantity} + "b\\=";
    const auto left =
        VimPattern::parse(atom, VimSearchDirection::forward, VimPatternCase::sensitive);
    const auto right =
        VimPattern::parse(group, VimSearchDirection::forward, VimPatternCase::sensitive);
    expect(left.has_value() && right.has_value() &&
               right.value().route() == core::VimPatternRoute::program &&
               left.value().route() != core::VimPatternRoute::program,
           "the atom multi stays on the stage 1 route and the group multi compiles");
    if (!left.has_value() || !right.has_value())
    {
        return;
    }
    expect(std::ranges::all_of(lines, [&](std::string_view line)
                               { return match_alike(left.value(), right.value(), line); }),
           "an atom multi and the same multi on a plain group match alike");
}

void verify_vim_pattern_copies_agree()
{
    constexpr std::array<std::string_view, 11> quantities{"*",        "\\+",    "\\=",    "\\{2,3}",
                                                          "\\{-1,3}", "\\{,2}", "\\{2,}", "\\{-}",
                                                          "\\{0}",    "\\{3}",  "\\{-2,}"};
    constexpr std::array<std::string_view, 2> units{"a", "."};
    for (const std::string_view unit : units)
    {
        for (const std::string_view quantity : quantities)
        {
            verify_copies_agree_for(unit, quantity);
        }
    }
}

} // namespace

void verify_vim_search_contracts()
{
    verify_vim_pattern_case();
    verify_vim_pattern_composing_case();
    verify_vim_search_snapshot_contracts();
    verify_vim_find_match();
    verify_search_offset();
    verify_vim_match_cycle();
    verify_vim_search_empty_lines();
    verify_vim_search_piece_lines();
    verify_vim_search_piece_candidates();
    verify_vim_search_piece_equivalence();
    verify_ex_incsearch_commands();
    verify_vim_pattern_subset();
    verify_vim_pattern_priority();
    verify_vim_pattern_evaluation_bounds();
    verify_vim_pattern_word_boundaries();
    verify_vim_pattern_rejections();
    verify_vim_pattern_abbreviations();
    verify_vim_search_object();
    verify_vim_match_from();
    verify_vim_last_match_ending_by();
    verify_vim_display_control_g();
    verify_vim_pattern_quantifier_ranges();
    verify_vim_pattern_quantifier_failures();
    verify_vim_pattern_quantifier_bounds();
    verify_vim_pattern_routes();
    verify_vim_pattern_program_routes();
    verify_vim_pattern_alternation_priority();
    verify_vim_pattern_group_iterations();
    verify_vim_pattern_program_failures();
    verify_vim_pattern_program_bounds();
    verify_vim_pattern_backtracking_refusals();
    verify_vim_pattern_close_revisits();
    verify_vim_pattern_copies_agree();
    verify_vim_pattern_composing();
    verify_vim_pattern_leading_composing();
    verify_vim_pattern_bound_routes();
    verify_vim_pattern_bound_ranges();
    verify_vim_pattern_bound_readers();
    verify_vim_pattern_bound_failures();
    verify_vim_search_scan();
    verify_vim_search_wrap();
    verify_vim_search_encoding();
    verify_vim_search_word();
    verify_vim_search_string();
    verify_vim_search_keys();
    verify_vim_search_operators();
    verify_vim_search_word_keys();
    verify_vim_search_messages();
    verify_vim_search_unwrapped_messages();
    verify_vim_search_quantifier_messages();
    verify_vim_search_input();
    verify_vim_search_history();
    verify_vim_search_dot();
}

void verify_vim_search_scope()
{
    verify_vim_search_fixtures();
    verify_vim_search_contracts();
}
} // namespace nenenib::tests
