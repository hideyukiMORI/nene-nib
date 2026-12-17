#include "CompletionEntries.hpp"

#include "CompletionCandidates.hpp"
#include "CompletionFuzzy.hpp"
#include "CompletionKind.hpp"
#include "CompletionKinds.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "VimCharacterBoundary.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr char ascii_case_gap = 'a' - 'A';

[[nodiscard]] constexpr char folded(char byte) noexcept
{
    return byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte + ascii_case_gap) : byte;
}

[[nodiscard]] bool starts_folded(std::string_view text, std::string_view prefix) noexcept
{
    return text.size() >= prefix.size() &&
           std::ranges::equal(text.substr(0, prefix.size()), prefix,
                              [](char left, char right) { return folded(left) == folded(right); });
}

// 升の残り budget の中で filter にあいまいに当てた点。升が足りなければ残りを 0 にして（以後の
// 候補はあいまいに当てない・ADR 0200 の 2026-12-17 の追補の決定 5）外れ。列の順に使うので決定的。
[[nodiscard]] std::optional<std::size_t>
budgeted_score(std::string_view typed, std::string_view filter, std::size_t &budget)
{
    if (budget == 0)
    {
        return std::nullopt;
    }
    const std::size_t cells = completion_fuzzy_cells(typed, filter);
    if (cells == 0)
    {
        return std::nullopt;
    }
    if (cells > budget)
    {
        budget = 0;
        return std::nullopt;
    }
    budget -= cells;
    return completion_fuzzy_score(typed, filter);
}

[[nodiscard]] CompletionEntry entry_of(const LspCompletionItem &item)
{
    return CompletionEntry{item.label,         item.detail,
                           item.filter_text,   item.insert_text,
                           item.edit_range,    CompletionSource::language_server,
                           item.snippet_stops, item.additional_edits,
                           item.resolve_item,  completion_kind_of_lsp(item.kind),
                           item.documentation};
}

// 語 word が LSP の候補のどれかと同じ綴りか。
[[nodiscard]] bool spelled(std::span<const CompletionEntry> server, std::string_view word) noexcept
{
    return std::ranges::any_of(server, [word](const CompletionEntry &entry)
                               { return entry.label == word || entry.insert == word; });
}

// 当たった範囲を Vim の 1 文字（code point と直後の幅 0 の列・vim_character_end）の境まで広げる
// （`cafe◌́` を `cafe` で引いても結合文字の途中で色を切らない・#2337）。広げて重なった範囲は 1 つに
// 畳む。
[[nodiscard]] std::vector<OffsetRange> whole_characters(std::string_view label,
                                                        std::vector<OffsetRange> ranges)
{
    std::vector<OffsetRange> whole;
    for (const OffsetRange &range : ranges)
    {
        const Offset begin = vim_character_continues(label, range.begin)
                                 ? vim_character_start(label, range.begin)
                                 : range.begin;
        const Offset end = vim_character_continues(label, range.end)
                               ? vim_character_end(label, vim_character_start(label, range.end))
                               : range.end;
        if (!whole.empty() && whole.back().end.value >= begin.value)
        {
            whole.back().end = Offset{std::max(whole.back().end.value, end.value)};
            continue;
        }
        whole.push_back(OffsetRange{begin, end});
    }
    return whole;
}
} // namespace

std::vector<CompletionEntry> completion_entries_of(const LspCompletionList &list)
{
    std::vector<std::size_t> order(list.items.size());
    for (std::size_t index = 0; index < order.size(); ++index)
    {
        order[index] = index;
    }
    std::ranges::sort(order,
                      [&list](std::size_t left, std::size_t right)
                      {
                          const int compared =
                              list.items[left].sort_text.compare(list.items[right].sort_text);
                          return compared != 0 ? compared < 0 : left < right;
                      });
    std::vector<CompletionEntry> entries;
    entries.reserve(order.size());
    for (const std::size_t index : order)
    {
        entries.push_back(entry_of(list.items[index]));
    }
    return entries;
}

std::vector<CompletionEntry> completion_entries(std::span<const CompletionEntry> server,
                                                std::span<const CompletionEntry> snippets,
                                                std::span<const CompletionCandidate> words)
{
    std::vector<CompletionEntry> entries;
    entries.reserve(server.size() + snippets.size() + words.size());
    entries.insert(entries.end(), server.begin(), server.end());
    entries.insert(entries.end(), snippets.begin(), snippets.end());
    for (const CompletionCandidate &word : words)
    {
        if (!spelled(server, word.word))
        {
            entries.push_back(CompletionEntry{word.word,
                                              {},
                                              word.word,
                                              word.word,
                                              std::nullopt,
                                              word.source,
                                              std::nullopt,
                                              {},
                                              nullptr,
                                              CompletionKind::word,
                                              {}});
        }
    }
    return entries;
}

std::vector<std::size_t> completion_prefix_matches(std::span<const CompletionEntry> entries,
                                                   std::string_view prefix)
{
    std::vector<std::size_t> matches;
    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        if (starts_folded(entries[index].filter, prefix))
        {
            matches.push_back(index);
        }
    }
    return matches;
}

std::vector<std::size_t> completion_matches(std::span<const CompletionEntry> entries,
                                            std::string_view typed)
{
    std::vector<std::size_t> matches;
    // 前方一致でない候補の（点・位置）。点の降順、同じ点は位置の昇順（std::stable_sort は使わない・
    // ARC-003）。
    std::vector<std::pair<std::size_t, std::size_t>> fuzzy;
    std::size_t budget = completion_fuzzy_cell_budget;
    for (std::size_t index = 0; index < entries.size(); ++index)
    {
        if (starts_folded(entries[index].filter, typed))
        {
            matches.push_back(index);
            continue;
        }
        const auto score = budgeted_score(typed, entries[index].filter, budget);
        if (score.has_value())
        {
            fuzzy.emplace_back(score.value(), index);
        }
    }
    std::ranges::sort(fuzzy,
                      [](const auto &left, const auto &right)
                      {
                          return left.first != right.first ? left.first > right.first
                                                           : left.second < right.second;
                      });
    matches.reserve(matches.size() + fuzzy.size());
    for (const auto &scored : fuzzy)
    {
        matches.push_back(scored.second);
    }
    return matches;
}

bool completion_prefix_kept(std::string_view typed) noexcept
{
    return completion_prefix_start(typed, typed.size()) == 0;
}

std::vector<OffsetRange> completion_label_hits(std::string_view typed, std::string_view label)
{
    if (typed.empty())
    {
        return {};
    }
    return whole_characters(label, starts_folded(label, typed)
                                       ? std::vector{OffsetRange{Offset{0}, Offset{typed.size()}}}
                                       : completion_fuzzy_ranges(typed, label));
}
} // namespace nenenib::core
