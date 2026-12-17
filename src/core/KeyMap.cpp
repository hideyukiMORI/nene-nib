#include "KeyMap.hpp"

#include "Offset.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimKeyNames.hpp"
#include "VimKeyNotation.hpp"
#include "VimStep.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace nenenib::core
{
namespace
{
using Keys = std::vector<VimKey>;
using KeySpan = std::span<const VimKey>;
using ParsedKeys = std::expected<Keys, KeyMapFailure>;
using ModeFlag = bool VimModeSet::*;

constexpr std::string_view map_prefix = "map.";
constexpr std::array<std::string_view, 2> leader_names{"<leader>", "<Leader>"};
// 設定の 1 行の鍵と値の端で読み手（KeyValueFields）が落とす空白。
constexpr std::string_view trimmed_spaces = " \t\r\v\f";
// 行の検査で `<leader>` の代わりに置く 1 打鍵（打鍵の数だけを数える）。
constexpr VimCharacter counted_leader{U'\\'};
// モードの文字と欄（同じ位置・書き戻しの順）。
constexpr std::string_view mode_letters = "nivxo";
constexpr std::array<ModeFlag, 5> mode_flags{&VimModeSet::normal, &VimModeSet::insert,
                                             &VimModeSet::visual, &VimModeSet::visual_only,
                                             &VimModeSet::operator_pending};

[[nodiscard]] constexpr bool name_character(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') ||
           (letter >= '0' && letter <= '9') || letter == '-';
}

// 先頭が `<名前>` の形（英数字と `-`）ならその長さ、違えば 0（`<` はただの文字）。
[[nodiscard]] std::size_t name_length(std::string_view text) noexcept
{
    if (!text.starts_with('<'))
    {
        return 0;
    }
    const auto close = text.find('>', 1);
    if (close == std::string_view::npos || close == 1)
    {
        return 0;
    }
    const auto inner = text.substr(1, close - 1);
    return std::ranges::all_of(inner, name_character) ? close + 1 : 0;
}

[[nodiscard]] std::expected<VimKey, KeyMapFailure> named_key(std::string_view name,
                                                             const std::optional<VimKey> &leader)
{
    if (std::ranges::find(leader_names, name) != leader_names.end())
    {
        if (!leader.has_value())
        {
            return std::unexpected(KeyMapFailure::bad_leader);
        }
        return leader.value();
    }
    auto key = vim_key_of_name(name);
    if (!key.has_value())
    {
        return std::unexpected(KeyMapFailure::unknown_key);
    }
    return std::move(key).value();
}

// text の先頭の 1 打鍵を keys に足して、読んだバイト数を返す。
[[nodiscard]] std::expected<std::size_t, KeyMapFailure>
append_key(Keys &keys, std::string_view text, const std::optional<VimKey> &leader)
{
    const auto length = name_length(text);
    if (length == 0)
    {
        keys.emplace_back(VimCharacter{code_point_at(text, Offset{0})});
        return next_code_point(text, Offset{0}).value;
    }
    auto key = named_key(text.substr(0, length), leader);
    if (!key.has_value())
    {
        return std::unexpected(key.error());
    }
    keys.push_back(std::move(key).value());
    return length;
}

// 鍵の記法の文字列を鍵の列へ。leader が無しなら `<leader>` は書けない。
[[nodiscard]] ParsedKeys keys_of_notation(std::string_view text,
                                          const std::optional<VimKey> &leader)
{
    if (!validate_utf8(text).has_value())
    {
        return std::unexpected(KeyMapFailure::unknown_key);
    }
    Keys keys;
    std::size_t at = 0;
    while (at < text.size())
    {
        const auto read = append_key(keys, text.substr(at), leader);
        if (!read.has_value())
        {
            return std::unexpected(read.error());
        }
        at += read.value();
    }
    return keys;
}

[[nodiscard]] std::expected<VimModeSet, KeyMapFailure> modes_of(std::string_view letters)
{
    VimModeSet modes;
    if (letters.empty())
    {
        return std::unexpected(KeyMapFailure::bad_modes);
    }
    for (const char letter : letters)
    {
        const auto index = mode_letters.find(letter);
        if (index == std::string_view::npos || modes.*mode_flags.at(index))
        {
            return std::unexpected(KeyMapFailure::bad_modes);
        }
        modes.*mode_flags.at(index) = true;
    }
    return modes;
}

// 設定の行の鍵か値として書いて同じ文字列に読み戻せるか（改行・端の空白が無い）。
[[nodiscard]] bool line_safe(std::string_view text) noexcept
{
    return text.find('\n') == std::string_view::npos &&
           (text.empty() || (trimmed_spaces.find(text.front()) == std::string_view::npos &&
                             trimmed_spaces.find(text.back()) == std::string_view::npos));
}

[[nodiscard]] std::expected<void, KeyMapFailure> counted_keys(std::string_view lhs,
                                                              std::string_view rhs)
{
    const std::optional<VimKey> leader{VimKey{counted_leader}};
    const auto left = keys_of_notation(lhs, leader);
    const auto right = keys_of_notation(rhs, leader);
    if (!left.has_value())
    {
        return std::unexpected(left.error());
    }
    if (!right.has_value())
    {
        return std::unexpected(right.error());
    }
    if (left.value().empty() || right.value().empty())
    {
        return std::unexpected(KeyMapFailure::empty_keys);
    }
    if (left.value().size() > key_map_lhs_limit)
    {
        return std::unexpected(KeyMapFailure::long_lhs);
    }
    return {};
}

[[nodiscard]] bool applies(const KeyMapping &mapping, VimMapMode mode) noexcept
{
    return mode_set_contains(mapping.modes, mode);
}

// whole が part で始まるか（part が長ければ偽）。
[[nodiscard]] bool starts_with(KeySpan whole, KeySpan part)
{
    return part.size() <= whole.size() && std::ranges::equal(part, whole.first(part.size()));
}

// rest が mode の行の左辺の途中（左辺より短い先頭）か。
[[nodiscard]] bool waits(const KeyMap &map, VimMapMode mode, KeySpan rest)
{
    return std::ranges::any_of(map.mappings,
                               [&](const KeyMapping &mapping)
                               {
                                   return applies(mapping, mode) &&
                                          mapping.lhs.size() > rest.size() &&
                                          starts_with(mapping.lhs, rest);
                               });
}

// rest の先頭に一致する mode の行のうち左辺が最も長いもの。
[[nodiscard]] const KeyMapping *longest(const KeyMap &map, VimMapMode mode, KeySpan rest)
{
    const KeyMapping *found = nullptr;
    for (const auto &mapping : map.mappings)
    {
        if (applies(mapping, mode) && starts_with(rest, mapping.lhs) &&
            (found == nullptr || mapping.lhs.size() > found->lhs.size()))
        {
            found = &mapping;
        }
    }
    return found;
}

void append(Keys &out, KeySpan keys)
{
    out.insert(out.end(), keys.begin(), keys.end());
}

// 右辺を生のまま keys に足し、1 段引き直す鍵の始まりの位置を返す（`noremap` は引き直さないので
// 終わり・右辺が左辺で始まるならその分は引き直さない・Vim と同じ）。
[[nodiscard]] std::size_t append_mapping(Keys &out, const KeyMapping &mapping)
{
    const std::size_t begin = out.size();
    append(out, mapping.rhs);
    if (!mapping.remap)
    {
        return out.size();
    }
    return starts_with(mapping.rhs, mapping.lhs) ? begin + mapping.lhs.size() : begin;
}

// rest の先頭の 1 つ（左辺が最も長い行か、無ければ 1 鍵）を emitted に 1 単位として流す。読んだ
// 鍵の数と、表の行に当たったかを返す。
[[nodiscard]] std::pair<std::size_t, bool> consume(const KeyMap &map, VimMapMode mode, KeySpan rest,
                                                   KeyMapEmit &emitted)
{
    const auto *found = longest(map, mode, rest);
    if (found == nullptr)
    {
        emitted.keys.push_back(rest.front());
        emitted.remaps.push_back(emitted.keys.size());
        emitted.ends.push_back(emitted.keys.size());
        emitted.mapped.push_back(false);
        return {1U, false};
    }
    emitted.remaps.push_back(append_mapping(emitted.keys, *found));
    emitted.ends.push_back(emitted.keys.size());
    emitted.mapped.push_back(true);
    return {found->lhs.size(), true};
}

// 待ちの無い 1 鍵を列を作らずに決める（待つなら Pending・表に当たらないなら Pass・当たるなら
// 無し）。表に行があっても Pass と最初の Pending の道は割り当てない（ADR 0176 の追補 27・#1276）。
[[nodiscard]] std::optional<KeyMapStep> alone_step(const KeyMap &map, VimMapMode mode,
                                                   const VimKey &key)
{
    const KeySpan alone{&key, 1U};
    if (waits(map, mode, alone))
    {
        return KeyMapPending{};
    }
    if (longest(map, mode, alone) == nullptr)
    {
        return KeyMapPass{};
    }
    return std::nullopt;
}

// 後の行が前の行の同じ左辺のモードを上書きする（`v` と `x` は同じ VISUAL）。
void override_modes(KeyMap &map, const KeyMapping &later)
{
    const bool visual = later.modes.visual || later.modes.visual_only;
    for (auto &earlier : map.mappings)
    {
        if (earlier.lhs != later.lhs)
        {
            continue;
        }
        earlier.modes.normal = earlier.modes.normal && !later.modes.normal;
        earlier.modes.insert = earlier.modes.insert && !later.modes.insert;
        earlier.modes.visual = earlier.modes.visual && !visual;
        earlier.modes.visual_only = earlier.modes.visual_only && !visual;
        earlier.modes.operator_pending =
            earlier.modes.operator_pending && !later.modes.operator_pending;
    }
    std::erase_if(map.mappings,
                  [](const KeyMapping &mapping) { return mode_set_empty(mapping.modes); });
}
} // namespace

std::expected<MapRow, KeyMapFailure> map_row_of(VimModeSet modes, std::string_view lhs,
                                                std::string_view rhs, bool remap)
{
    if (mode_set_empty(modes))
    {
        return std::unexpected(KeyMapFailure::bad_modes);
    }
    if (!line_safe(lhs) || !line_safe(rhs) || lhs.find('=') != std::string_view::npos ||
        (remap && rhs.starts_with('!')))
    {
        return std::unexpected(KeyMapFailure::unwritable);
    }
    const auto counted = counted_keys(lhs, rhs);
    if (!counted.has_value())
    {
        return std::unexpected(counted.error());
    }
    return MapRow{modes, std::string(lhs), std::string(rhs), remap};
}

std::expected<MapRow, KeyMapFailure> parse_map_line(std::string_view key, std::string_view value)
{
    if (!key.starts_with(map_prefix))
    {
        return std::unexpected(KeyMapFailure::malformed_key);
    }
    const auto rest = key.substr(map_prefix.size());
    const auto dot = rest.find('.');
    if (dot == std::string_view::npos)
    {
        return std::unexpected(KeyMapFailure::malformed_key);
    }
    const auto modes = modes_of(rest.substr(0, dot));
    if (!modes.has_value())
    {
        return std::unexpected(modes.error());
    }
    const bool remap = !value.starts_with('!');
    return map_row_of(modes.value(), rest.substr(dot + 1), remap ? value : value.substr(1), remap);
}

std::string map_line_key(const MapRow &row)
{
    std::string key(map_prefix);
    for (std::size_t index = 0; index < mode_letters.size(); ++index)
    {
        if (row.modes.*mode_flags.at(index))
        {
            key += mode_letters[index];
        }
    }
    key += '.';
    key += row.lhs;
    return key;
}

std::string map_line_value(const MapRow &row)
{
    return row.remap ? row.rhs : "!" + row.rhs;
}

std::expected<std::vector<VimKey>, KeyMapFailure> vim_keys_of_notation(std::string_view text)
{
    return keys_of_notation(text, std::nullopt);
}

std::expected<VimKey, KeyMapFailure> parse_map_leader(std::string_view text)
{
    // 端の空白は設定の行の読み手が落とすので書けない（空白の leader は `<Space>` と書く）。
    auto keys = keys_of_notation(text, std::nullopt);
    if (!line_safe(text) || !keys.has_value() || keys.value().size() != 1)
    {
        return std::unexpected(KeyMapFailure::bad_leader);
    }
    return std::move(keys).value().front();
}

std::optional<std::string_view> unknown_key_name(std::string_view text)
{
    std::size_t at = 0;
    while (at < text.size())
    {
        const auto length = name_length(text.substr(at));
        if (length == 0)
        {
            ++at;
            continue;
        }
        const auto name = text.substr(at, length);
        if (std::ranges::find(leader_names, name) == leader_names.end() &&
            !vim_key_of_name(name).has_value())
        {
            return name;
        }
        at += length;
    }
    return std::nullopt;
}

std::vector<std::string_view> known_key_names()
{
    std::vector<std::string_view> names;
    names.reserve(vim_key_names.size() + 1);
    for (const auto &key : vim_key_names)
    {
        names.push_back(key.text);
    }
    names.push_back(leader_names.front());
    return names;
}

std::expected<KeyMap, KeyMapFailure> key_map_of(const EditorSettings &settings)
{
    const auto leader = parse_map_leader(settings.mapleader);
    if (!leader.has_value())
    {
        return std::unexpected(leader.error());
    }
    KeyMap map;
    for (const auto &row : settings.maps)
    {
        const auto checked = map_row_of(row.modes, row.lhs, row.rhs, row.remap);
        if (!checked.has_value())
        {
            return std::unexpected(checked.error());
        }
        auto lhs = keys_of_notation(row.lhs, leader.value());
        auto rhs = keys_of_notation(row.rhs, leader.value());
        KeyMapping mapping{row.modes, std::move(lhs).value(), std::move(rhs).value(), row.remap};
        override_modes(map, mapping);
        map.mappings.push_back(std::move(mapping));
    }
    return map;
}

std::optional<VimMapMode> vim_map_mode_of(const VimState &state, const VimKey &front) noexcept
{
    if (state.input_wait.has_value() || vim_continues_count(state, front))
    {
        return std::nullopt;
    }
    switch (state.mode)
    {
    case VimMode::normal:
        return state.pending.has_value() ? VimMapMode::operator_pending : VimMapMode::normal;
    case VimMode::insert:
        return VimMapMode::insert;
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return VimMapMode::visual;
    }
    std::unreachable();
}

KeyMapStep key_map_step(const KeyMap &map, VimMapMode mode, std::span<const VimKey> pending,
                        const VimKey &key)
{
    if (map.mappings.empty())
    {
        return KeyMapPass{};
    }
    if (pending.empty())
    {
        if (auto settled = alone_step(map, mode, key); settled.has_value())
        {
            return std::move(settled).value();
        }
    }
    Keys buffer(pending.begin(), pending.end());
    buffer.push_back(key);
    const KeySpan whole{buffer};
    KeyMapEmit emitted;
    bool mapped = false;
    std::size_t at = 0;
    while (at < whole.size() && !waits(map, mode, whole.subspan(at)))
    {
        const auto [count, row] = consume(map, mode, whole.subspan(at), emitted);
        at += count;
        mapped = mapped || row;
        emitted.reads.push_back(at);
    }
    if (emitted.keys.empty())
    {
        return KeyMapPending{};
    }
    if (!mapped && pending.empty())
    {
        return KeyMapPass{};
    }
    emitted.waiting.assign(whole.begin() + static_cast<std::ptrdiff_t>(at), whole.end());
    return emitted;
}

KeyMapEmit key_map_flush(const KeyMap &map, VimMapMode mode, std::span<const VimKey> pending)
{
    KeyMapEmit flushed;
    std::size_t at = 0;
    while (at < pending.size())
    {
        at += consume(map, mode, pending.subspan(at), flushed).first;
        flushed.reads.push_back(at);
    }
    return flushed;
}

std::pair<std::size_t, std::span<const VimKey>>
rhs_unit_step(const KeyMap &map, std::optional<VimMapMode> mode, std::span<const VimKey> rest)
{
    const auto *found = mode.has_value() ? longest(map, mode.value(), rest) : nullptr;
    if (found == nullptr)
    {
        return {1U, rest.first(1)};
    }
    return {found->lhs.size(), KeySpan{found->rhs}};
}
} // namespace nenenib::core
