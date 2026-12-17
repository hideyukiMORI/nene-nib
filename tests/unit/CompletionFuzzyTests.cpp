// 契約 --completion-face のあいまいな絞り込み（Issue #2328・ADR 0200 の 2026-12-17 の追補）。core
// の 点（語の頭・CamelCase・`_` の後・続いた字・大小の一致・1
// 字目は語の頭だけ・貪欲にしない・UTF-8・
// 上限）と当たった字の範囲、面の順（前方一致が列の順のまま上・その下にあいまいな候補を点の順・同じ
// 点は列の位置の順・決定的）、升の上限を使い切った後の答え、通常モードの面の道（あいまいな候補が
// 出る・ゴーストは前方一致の行だけ・確定は語の頭から置き換える）。窓も言語サーバーも使わない。
#include "ChooseCompletion.hpp"
#include "CompletionEntries.hpp"
#include "CompletionEntry.hpp"
#include "CompletionFuzzy.hpp"
#include "CompletionKind.hpp"
#include "CompletionSource.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "GhostTextSupport.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VisibleLines.hpp"

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

[[nodiscard]] core::CompletionEntry entry_of(std::string filter)
{
    return core::CompletionEntry{filter,
                                 {},
                                 filter,
                                 filter,
                                 std::nullopt,
                                 core::CompletionSource::buffer,
                                 std::nullopt,
                                 {},
                                 nullptr,
                                 core::CompletionKind::word,
                                 {}};
}

[[nodiscard]] std::vector<core::CompletionEntry> entries_of(const std::vector<std::string> &filters)
{
    std::vector<core::CompletionEntry> entries;
    for (const std::string &filter : filters)
    {
        entries.push_back(entry_of(filter));
    }
    return entries;
}

[[nodiscard]] std::vector<core::OffsetRange>
ranges(std::initializer_list<std::pair<std::size_t, std::size_t>> spans)
{
    std::vector<core::OffsetRange> result;
    for (const auto &[begin, end] : spans)
    {
        result.push_back(core::OffsetRange{core::Offset{begin}, core::Offset{end}});
    }
    return result;
}

// 点の表: 語の境目・続いた字・大小の一致。1 字目は語の頭だけ。
void verify_scores()
{
    expect(core::completion_fuzzy_score("gUN", "getUserName").has_value() &&
               core::completion_fuzzy_score("usrnm", "user_name").has_value(),
           "letters that appear in order match across CamelCase heads and underscores");
    expect(core::completion_fuzzy_score("gUN", "getUserName").value_or(0) >
               core::completion_fuzzy_score("gun", "getUserName").value_or(0),
           "a letter with the same case scores higher than a letter folded from the other case");
    expect(core::completion_fuzzy_score("ab", "a_b").value_or(0) >
                   core::completion_fuzzy_score("ab", "a_xb").value_or(0) &&
               core::completion_fuzzy_score("ab", "abx").value_or(0) >
                   core::completion_fuzzy_score("ab", "a_b").value_or(0),
           "a consecutive letter beats a word head and a word head beats a plain letter");
    expect(!core::completion_fuzzy_score("n", "main").has_value() &&
               core::completion_fuzzy_score("n", "user_name").has_value() &&
               core::completion_fuzzy_score("n", "userName").has_value() &&
               !core::completion_fuzzy_score("am", "xam").has_value(),
           "the first letter matches only at a word head, a CamelCase head or after `_`");
    expect(!core::completion_fuzzy_score("", "main").has_value() &&
               !core::completion_fuzzy_score("mx", "main").has_value(),
           "an empty query and letters that do not appear in order do not match");
    expect(core::completion_fuzzy_ranges("ab", "a_xab_b") == ranges({{0, 1}, {6, 7}}),
           "the best placement is chosen over the greedy one");
    expect(core::completion_fuzzy_ranges("gUN", "getUserName") ==
                   ranges({{0, 1}, {3, 4}, {7, 8}}) &&
               core::completion_fuzzy_ranges("get", "getUserName") == ranges({{0, 3}}) &&
               core::completion_fuzzy_ranges("zz", "getUserName").empty(),
           "matched letters come back as byte ranges and consecutive letters fold into one");
    expect(
        core::completion_fuzzy_ranges("\xE6\x97\xA5\xE8\xAA\x9E",
                                      "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E") ==
                ranges({{0, 3}, {6, 9}}) &&
            !core::completion_fuzzy_score("\xE6\x9C\xAC", "\xE6\x97\xA5\xE6\x9C\xAC").has_value(),
        "multibyte letters match whole code points and a letter after a multibyte one is not "
        "a word head");
    const std::string long_typed(core::completion_fuzzy_typed_limit + 1, 'a');
    const std::string long_word(core::completion_fuzzy_word_limit + 1, 'a');
    expect(!core::completion_fuzzy_score(long_typed, long_typed).has_value() &&
               !core::completion_fuzzy_score("a", long_word).has_value() &&
               core::completion_fuzzy_score("a", long_word.substr(1)).has_value(),
           "a query or a word beyond the limits does not match fuzzily");
}

// 面の順: 前方一致が列の順のまま先、その下にあいまいな候補を点の降順・同じ点は列の位置の順。
void verify_order()
{
    const auto entries = entries_of({"a_xb", "a_b", "xab", "AB", "a_yb", "abc"});
    expect(core::completion_matches(entries, "ab") == std::vector<std::size_t>{3, 5, 1, 0, 4},
           "prefix matches keep the list order on top and fuzzy matches follow by score");
    expect(core::completion_prefix_matches(entries, "ab") == std::vector<std::size_t>{3, 5},
           "the prefix-only narrowing keeps only the prefix matches");
    const auto reversed = entries_of({"a_yb", "a_xb"});
    expect(core::completion_matches(reversed, "ab") == std::vector<std::size_t>{0, 1} &&
               core::completion_matches(entries, "ab") == core::completion_matches(entries, "ab"),
           "equal scores keep the list order and the result is the same every time");
    expect(core::completion_matches(entries, "") == std::vector<std::size_t>{0, 1, 2, 3, 4, 5},
           "nothing typed keeps every entry in list order");
    const auto shown = core::completion_matches(entries, "ab");
    bool ordered = true;
    for (std::size_t index = 3; index < shown.size(); ++index)
    {
        const auto left =
            core::completion_fuzzy_score("ab", entries.at(shown.at(index - 1)).filter);
        const auto right = core::completion_fuzzy_score("ab", entries.at(shown.at(index)).filter);
        ordered = ordered && (left.value_or(0) > right.value_or(0) ||
                              (left == right && shown.at(index - 1) < shown.at(index)));
    }
    expect(ordered, "the fuzzy part never puts a lower score or a later position first");
}

// 升の上限: 列の順に使い、使い切ったら残りの候補はあいまいに当てない。前方一致は全部見る。
void verify_budget()
{
    const std::string word = "x_" + std::string(core::completion_fuzzy_word_limit - 2, 'a');
    const std::size_t cells = core::completion_fuzzy_cells("aa", word);
    const std::size_t fit = core::completion_fuzzy_cell_budget / cells;
    std::vector<std::string> filters(fit + 3, word);
    filters.push_back("aab");
    const auto entries = entries_of(filters);
    std::vector<std::size_t> expected{fit + 3};
    for (std::size_t index = 0; index < fit; ++index)
    {
        expected.push_back(index);
    }
    expect(cells == 2 * core::completion_fuzzy_word_limit &&
               core::completion_fuzzy_cells("zz", word) == 0 &&
               core::completion_fuzzy_cells("", word) == 0,
           "the cells are the typed letters times the word letters, and a miss costs none");
    expect(core::completion_matches(entries, "aa") == expected,
           "fuzzy matching stops once the cell budget is spent, and a later prefix match still "
           "comes first");
    const std::string over(core::completion_fuzzy_typed_limit + 1, 'a');
    expect(core::completion_fuzzy_cells(over, "x_" + over) ==
                   (core::completion_fuzzy_typed_limit + 1) *
                       (core::completion_fuzzy_typed_limit + 3) &&
               !core::completion_fuzzy_score(over, "x_" + over).has_value(),
           "a query over the limit is still charged to the budget and does not match");
}

// 通常モードの面: あいまいな候補が前方一致の下に出て、行の当たった字の範囲が frame に届く。
// ゴーストは前方一致の行だけ。確定は語の頭から置き換える。
void verify_face()
{
    Editing editing(ghost::plain_settings(true));
    static_cast<void>(editing.controller().apply(app::VisibleLines{ghost::shown_lines}));
    static_cast<void>(ghost::typed(editing, "user_name userName unused u"));
    static_cast<void>(ghost::opened(editing));
    const auto narrowed = ghost::typed(editing, "n");
    const auto &face = narrowed.completion.value_or(app::CompletionView{});
    std::vector<std::string> labels;
    for (const auto &row : face.rows)
    {
        labels.push_back(row.label);
    }
    expect(labels == std::vector<std::string>{"unused", "user_name", "userName"} && face.total == 3,
           "the prefix match stays on top and fuzzy matches follow by score");
    expect(ghost::ghost_of(narrowed) == "used", "the prefix row shows its ghost text");
    const auto down = ghost::stepped(editing, app::CompletionStep::next);
    expect(ghost::ghost_of(down) == "<none>", "a fuzzy row shows no ghost text");
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(ghost::text_of(editing) == "user_name userName unused user_name",
           "choosing a fuzzy row replaces the typed letters from the word start");
}
} // namespace

void verify_completion_fuzzy()
{
    verify_scores();
    verify_order();
    verify_budget();
    verify_face();
}
} // namespace nenenib::tests
