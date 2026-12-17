// Vim の 'showcmd' の字（#2356）。表は Vim 9.1 の実測（`--not-a-term` の最下行・
// `D:/NeNeNib/temp/2356/showcmd_probe.py`）を写した物。
#include "VimShownCommand.hpp"

#include "EasyMotionKind.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Utf8.hpp"
#include "VimBlockRange.hpp"
#include "VimCharacter.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimCharacterSearchKind.hpp"
#include "VimColumnWish.hpp"
#include "VimCount.hpp"
#include "VimMode.hpp"
#include "VimOperator.hpp"
#include "VimPrefix.hpp"
#include "VimRegisterSelection.hpp"
#include "VimSearchPattern.hpp"
#include "VimSpecialKey.hpp"
#include "VimTextObjectScope.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

namespace nenenib::core
{
namespace
{
using SpecialKeyText = std::pair<VimSpecialKey, std::string_view>;

// 特別な鍵の書き方（制御の鍵は `^` と字・矢印などは Vim の端末の名前で、Vim は前に内部の 0x80 を
// 置くが画面には字として出ないので書かない）。VimSpecialKey の宣言の順。
constexpr std::array<SpecialKeyText, 27> special_key_texts{{
    {VimSpecialKey::escape, "^["},      {VimSpecialKey::enter, "^M"},
    {VimSpecialKey::backspace, "kb"},   {VimSpecialKey::arrow_left, "kl"},
    {VimSpecialKey::arrow_right, "kr"}, {VimSpecialKey::arrow_up, "ku"},
    {VimSpecialKey::arrow_down, "kd"},  {VimSpecialKey::control_r, "^R"},
    {VimSpecialKey::home, "kh"},        {VimSpecialKey::end, "@7"},
    {VimSpecialKey::page_up, "kP"},     {VimSpecialKey::page_down, "kN"},
    {VimSpecialKey::control_d, "^D"},   {VimSpecialKey::control_u, "^U"},
    {VimSpecialKey::control_f, "^F"},   {VimSpecialKey::control_b, "^B"},
    {VimSpecialKey::control_v, "^V"},   {VimSpecialKey::control_w, "^W"},
    {VimSpecialKey::control_a, "^A"},   {VimSpecialKey::control_x, "^X"},
    {VimSpecialKey::control_o, "^O"},   {VimSpecialKey::control_e, "^E"},
    {VimSpecialKey::control_y, "^Y"},   {VimSpecialKey::delete_key, "kD"},
    {VimSpecialKey::control_n, "^N"},   {VimSpecialKey::control_p, "^P"},
    {VimSpecialKey::control_t, "^T"},
}};

[[nodiscard]] consteval bool special_key_texts_in_order() noexcept
{
    for (std::size_t index = 0; index < special_key_texts.size(); ++index)
    {
        if (std::to_underlying(special_key_texts.at(index).first) != index)
        {
            return false;
        }
    }
    return std::to_underlying(VimSpecialKey::control_t) + 1U == special_key_texts.size();
}
static_assert(special_key_texts_in_order(), "special_key_texts follows VimSpecialKey");

using PrefixText = std::pair<VimPrefix, std::string_view>;

// 1 鍵を待つ接頭辞の書き方（打った鍵のまま・`Ctrl-w` は `^W`）。VimPrefix の宣言の順。
constexpr std::array<PrefixText, 18> prefix_texts{{
    {VimPrefix::g, "g"},
    {VimPrefix::r, "r"},
    {VimPrefix::q, "q"},
    {VimPrefix::at, "@"},
    {VimPrefix::quote, "\""},
    {VimPrefix::z, "z"},
    {VimPrefix::window_command, "^W"},
    {VimPrefix::mark, "m"},
    {VimPrefix::mark_line, "'"},
    {VimPrefix::mark_exact, "`"},
    {VimPrefix::insert_register, "^R"},
    {VimPrefix::insert_control_g, "^G"},
    {VimPrefix::bracket_back, "["},
    {VimPrefix::bracket_forward, "]"},
    {VimPrefix::leader, "\\"},
    {VimPrefix::leader_leader, "\\\\"},
    {VimPrefix::g_references, "gr"},
    {VimPrefix::zet, "Z"},
}};

[[nodiscard]] consteval bool prefix_texts_in_order() noexcept
{
    for (std::size_t index = 0; index < prefix_texts.size(); ++index)
    {
        if (std::to_underlying(prefix_texts.at(index).first) != index)
        {
            return false;
        }
    }
    return std::to_underlying(VimPrefix::zet) + 1U == prefix_texts.size();
}
static_assert(prefix_texts_in_order(), "prefix_texts follows VimPrefix");

using OperatorText = std::pair<VimOperator, std::string_view>;

// オペレータの鍵（VimOperator の宣言の順）。
constexpr std::array<OperatorText, 9> operator_texts{{
    {VimOperator::remove, "d"},
    {VimOperator::change, "c"},
    {VimOperator::yank, "y"},
    {VimOperator::toggle_case, "g~"},
    {VimOperator::lower_case, "gu"},
    {VimOperator::upper_case, "gU"},
    {VimOperator::shift_right, ">"},
    {VimOperator::shift_left, "<"},
    {VimOperator::comment, "gc"},
}};

[[nodiscard]] consteval bool operator_texts_in_order() noexcept
{
    for (std::size_t index = 0; index < operator_texts.size(); ++index)
    {
        if (std::to_underlying(operator_texts.at(index).first) != index)
        {
            return false;
        }
    }
    return std::to_underlying(VimOperator::comment) + 1U == operator_texts.size();
}
static_assert(operator_texts_in_order(), "operator_texts follows VimOperator");

[[nodiscard]] std::string_view character_search_text(VimCharacterSearchKind kind) noexcept
{
    switch (kind)
    {
    case VimCharacterSearchKind::find_forward:
        return "f";
    case VimCharacterSearchKind::find_backward:
        return "F";
    case VimCharacterSearchKind::till_forward:
        return "t";
    case VimCharacterSearchKind::till_backward:
        return "T";
    }
    std::unreachable();
}

[[nodiscard]] std::string_view text_object_text(VimTextObjectScope scope) noexcept
{
    switch (scope)
    {
    case VimTextObjectScope::inner:
        return "i";
    case VimTextObjectScope::around:
        return "a";
    }
    std::unreachable();
}

// イージーモーションの動作の鍵（`\\` の後ろ・VimKeyTable の vim_easymotion_kind_for の逆）。
[[nodiscard]] std::string_view easy_motion_key(EasyMotionKind kind) noexcept
{
    switch (kind)
    {
    case EasyMotionKind::word_start_after:
        return "w";
    case EasyMotionKind::word_start_before:
        return "b";
    case EasyMotionKind::word_end_after:
        return "e";
    case EasyMotionKind::line_below:
        return "j";
    case EasyMotionKind::line_above:
        return "k";
    case EasyMotionKind::character_after:
        return "f";
    case EasyMotionKind::character_before:
        return "F";
    case EasyMotionKind::character_around:
        return "s";
    case EasyMotionKind::word_start_around:
        return "l";
    }
    std::unreachable();
}

// 1 鍵の待ちの書き方（`Ctrl-w` の前後の回数は window_keys が書く）。
[[nodiscard]] std::string wait_text(const VimInputWait &wait)
{
    return std::visit(
        [](const auto &value) -> std::string
        {
            using Wait = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<Wait, VimCharacterSearchKind>)
            {
                return std::string(character_search_text(value));
            }
            else if constexpr (std::is_same_v<Wait, VimPrefix>)
            {
                return std::string(prefix_texts.at(std::to_underlying(value)).second);
            }
            else if constexpr (std::is_same_v<Wait, VimTextObjectScope>)
            {
                return std::string(text_object_text(value));
            }
            else
            {
                return "\\\\" + std::string(easy_motion_key(value));
            }
        },
        wait);
}

[[nodiscard]] std::string count_text(const std::optional<VimCount> &count)
{
    return count.has_value() ? std::to_string(count.value().value) : std::string{};
}

// `"{name}`（`"A` の追記は大文字で打った鍵のまま）。
[[nodiscard]] std::string register_text(const std::optional<VimRegisterSelection> &selected)
{
    if (!selected.has_value())
    {
        return {};
    }
    const auto &selection = selected.value();
    const bool upper = selection.append && selection.name >= 'a' && selection.name <= 'z';
    const char name = upper ? static_cast<char>(selection.name - 'a' + 'A') : selection.name;
    return std::string{'"', name};
}

[[nodiscard]] bool waits_for_window(const VimState &state) noexcept
{
    const auto *const prefix =
        state.input_wait.has_value() ? std::get_if<VimPrefix>(&state.input_wait.value()) : nullptr;
    return prefix != nullptr && *prefix == VimPrefix::window_command;
}

// `Ctrl-w` の待ち。前の回数・`^W`・後ろの桁の順（後ろの桁を打つと engine は前の回数を 1 で
// 補うので、1 は打たなかった回数として書かない）。
[[nodiscard]] std::string window_keys(const VimState &state)
{
    if (!state.register_count.has_value())
    {
        return count_text(state.count) + "^W";
    }
    const auto &counted = state.register_count.value();
    const std::string before =
        counted.before.value == 1 ? std::string{} : std::to_string(counted.before.value);
    return before + "^W" + count_text(counted.typed);
}

// engine の待ちの状態を打った順の鍵へ戻す。
[[nodiscard]] std::string engine_keys(const VimState &state)
{
    if (waits_for_window(state))
    {
        return window_keys(state);
    }
    std::string keys;
    if (state.pending.has_value())
    {
        const auto &pending = state.pending.value();
        keys = register_text(state.selected_register) + count_text(pending.count) +
               std::string(operator_texts.at(std::to_underlying(pending.operation)).second) +
               count_text(state.count);
    }
    else if (state.register_count.has_value())
    {
        const auto &counted = state.register_count.value();
        keys = std::to_string(counted.before.value) + register_text(state.selected_register) +
               count_text(counted.typed);
    }
    else
    {
        keys = register_text(state.selected_register) + count_text(state.count);
    }
    if (state.input_wait.has_value())
    {
        keys += wait_text(state.input_wait.value());
    }
    return keys;
}

// UTF-8 の続きのバイト（10xxxxxx）か。
[[nodiscard]] bool continues_code_point(char byte) noexcept
{
    constexpr unsigned top_bits = 0xC0U;
    constexpr unsigned continuation = 0x80U;
    return (static_cast<unsigned char>(byte) & top_bits) == continuation;
}

// 後ろの vim_shown_command_bytes バイトを残す（字の途中では切らない・Vim の add_to_showcmd）。
[[nodiscard]] std::string kept_tail(std::string keys)
{
    std::size_t from =
        keys.size() > vim_shown_command_bytes ? keys.size() - vim_shown_command_bytes : 0;
    while (from < keys.size() && continues_code_point(keys.at(from)))
    {
        ++from;
    }
    return keys.substr(from);
}

// 選択の終わりの文字を読む窓のバイト数（結合文字の長い列もこの中に収まるとする）。
constexpr std::size_t end_character_window = 256;

// content の at から始まる Vim の 1 文字の終わり。ASCII の次が表示できる ASCII（幅 0 でない）か
// 終わりなら 1 バイトで、ほかは vim_character_end（#2356 のレビュー・ASCII
// の長い選択を速く数える）。
[[nodiscard]] Offset counted_character_end(std::string_view content, Offset at)
{
    constexpr unsigned char ascii_end = 0x80;
    constexpr unsigned char printable_first = 0x20;
    constexpr unsigned char printable_end = 0x7F;
    const auto byte = [content](std::size_t index)
    { return static_cast<unsigned char>(content[index]); };
    const std::size_t next = at.value + 1;
    if (byte(at.value) < ascii_end &&
        (next == content.size() || (byte(next) >= printable_first && byte(next) < printable_end)))
    {
        return Offset{next};
    }
    return vim_character_end(content, at);
}

// content を頭から stop の文字まで（through なら全部）Vim の 1
// 文字で数え、字数と読み終えたバイトを返す。
[[nodiscard]] std::pair<std::size_t, std::size_t> counted_characters(std::string_view content,
                                                                     std::size_t stop, bool through)
{
    std::size_t characters = 0;
    Offset at{0};
    while (at.value < content.size() && (through || at.value <= stop))
    {
        ++characters;
        at = counted_character_end(content, at);
    }
    return {characters, at.value};
}

// 1 行の中の文字単位の選択の大きさ。begin から end の文字まで（end が行の終わりなら Vim の NUL の
// 1 文字 1 バイトを足す・`v$` も行末まで）を Vim の 1 文字で数える。読む範囲が上限を超えたら空。
[[nodiscard]] std::string characters_size(const VimState &state, const TextBuffer &text,
                                          const Selection &selection)
{
    const OffsetRange ordered = selection_range(selection);
    const Offset line_end = text.line_end(text.line_containing(ordered.end));
    // 狙う桁が無ければ希望は at_column（detail::wanted_column_of
    // は桁を行頭から数えるので呼ばない）。
    const bool to_line_end = selection.caret.value == ordered.end.value &&
                             state.wanted_column.has_value() &&
                             state.wanted_column.value().wish == VimColumnWish::at_line_end;
    const bool past_content = to_line_end || ordered.end.value >= line_end.value;
    if ((past_content ? line_end.value : ordered.end.value) - ordered.begin.value >
        vim_shown_size_limit_bytes)
    {
        return {};
    }
    const std::size_t last =
        past_content ? line_end.value
                     : std::min(line_end.value, ordered.end.value + end_character_window);
    const std::string content = text.text_range(ordered.begin, Offset{last});
    const auto [counted, read] =
        counted_characters(content, ordered.end.value - ordered.begin.value, past_content);
    // 行の終わりを越えるなら Vim の NUL の 1 文字 1 バイト。
    const std::size_t characters = counted + (past_content ? 1 : 0);
    const std::size_t bytes = read + (past_content ? 1 : 0);
    return bytes == characters ? std::to_string(characters)
                               : std::to_string(characters) + "-" + std::to_string(bytes);
}

// 行頭から at までのバイト数（桁の索引を持たない本文で virtual_column が歩く量）。
[[nodiscard]] std::size_t line_prefix_bytes(const TextBuffer &text, Offset at)
{
    return at.value - text.line_start(text.line_containing(at)).value;
}

// 矩形の桁を数えるのに歩くバイト数。桁の索引（virtual_columns）を持つ本文は索引から引くので 0。
// 持たない本文は、2 つの角の行頭からの長さ（`$` ならキャレットの行の全部と錨の行頭から）。
[[nodiscard]] std::size_t block_walk_bytes(const TextBuffer &text, const Selection &selection,
                                           bool to_line_end)
{
    if (text.has_virtual_columns())
    {
        return 0;
    }
    const LineNumber caret_line = text.line_containing(selection.caret);
    const std::size_t caret =
        to_line_end ? text.line_end(caret_line).value - text.line_start(caret_line).value
                    : line_prefix_bytes(text, selection.caret);
    return caret + line_prefix_bytes(text, selection.anchor);
}

// 矩形の幅（Vim の getvcols: 2 つの角の最初の桁の小さいほうから最後の桁の大きいほうまで）。`$` の
// 矩形はキャレットが行末（内容の幅＋1 の桁）にいるとして数える（実測 `<C-v>j$` は行末まで）。
// 桁の索引なしで歩く量が上限を超えたら値なし。
[[nodiscard]] std::optional<std::size_t>
block_columns(const VimState &state, const TextBuffer &text, const Selection &selection)
{
    const bool to_line_end = state.wanted_column.has_value() &&
                             state.wanted_column.value().wish == VimColumnWish::at_line_end;
    if (block_walk_bytes(text, selection, to_line_end) > vim_shown_size_limit_bytes)
    {
        return std::nullopt;
    }
    if (!to_line_end)
    {
        return vim_block_width(text, selection, std::nullopt).columns;
    }
    const std::size_t caret = line_virtual_width(text, text.line_containing(selection.caret)) + 1;
    const std::size_t left = std::min(virtual_column(text, selection.anchor).value, caret);
    const std::size_t right = std::max(virtual_column_end(text, selection.anchor).value, caret);
    return right - left + 1;
}

// 矩形の大きさ（`{行}x{桁}`・桁を数えないなら空）。
[[nodiscard]] std::string block_size(const VimState &state, const TextBuffer &text,
                                     const Selection &selection, std::size_t lines)
{
    const auto columns = block_columns(state, text, selection);
    return columns.has_value() ? std::to_string(lines) + "x" + std::to_string(columns.value())
                               : std::string{};
}

// 打ちかけの鍵が無い VISUAL の選択の大きさ（Vim の clear_showcmd・前の 10 バイトで切る）。
[[nodiscard]] std::string visual_size(const VimState &state, const TextBuffer &text,
                                      const Selection &selection)
{
    const OffsetRange ordered = selection_range(selection);
    const std::size_t lines =
        text.line_containing(ordered.end).value - text.line_containing(ordered.begin).value + 1;
    std::string size;
    switch (state.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        return {};
    case VimMode::visual_line:
        size = std::to_string(lines);
        break;
    case VimMode::visual_block:
        size = block_size(state, text, selection, lines);
        break;
    case VimMode::visual:
        size = lines > 1 ? std::to_string(lines) : characters_size(state, text, selection);
        break;
    }
    return size.substr(0, vim_shown_command_bytes);
}
// 1 文字の鍵の書き方（Vim の transchar・空白は add_to_showcmd が `<20>` にする）。
[[nodiscard]] std::string character_text(char32_t code)
{
    constexpr char32_t space = U' ';
    constexpr char32_t del = 0x7F;
    constexpr char32_t control_end = 0x20;
    constexpr char32_t control_base = U'@';
    if (code == space)
    {
        return "<20>";
    }
    if (code == del)
    {
        return "^?";
    }
    if (code < control_end)
    {
        return std::string{'^', static_cast<char>(code + control_base)};
    }
    std::string text;
    append_utf8(text, code);
    return text;
}
} // namespace

std::string vim_shown_key(const VimKey &key)
{
    return std::visit(
        [](const auto &value) -> std::string
        {
            using Key = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<Key, VimCharacter>)
            {
                return character_text(value.code);
            }
            else if constexpr (std::is_same_v<Key, VimSpecialKey>)
            {
                return std::string(special_key_texts.at(std::to_underlying(value)).second);
            }
            else
            {
                return {};
            }
        },
        key);
}

std::string vim_shown_keys(const VimState &state, std::span<const VimKey> map_pending)
{
    if (state.mode == VimMode::insert)
    {
        return {};
    }
    std::string keys = engine_keys(state);
    for (const VimKey &key : map_pending)
    {
        keys += vim_shown_key(key);
    }
    return keys.empty() ? std::string{} : kept_tail(std::move(keys));
}

std::string vim_visual_size(const VimState &state, const TextBuffer &text,
                            const Selection &selection)
{
    return visual_size(state, text, selection);
}

std::string vim_shown_command(const VimState &state, const TextBuffer &text,
                              const Selection &selection, std::span<const VimKey> map_pending)
{
    std::string keys = vim_shown_keys(state, map_pending);
    return keys.empty() ? vim_visual_size(state, text, selection) : keys;
}
} // namespace nenenib::core
