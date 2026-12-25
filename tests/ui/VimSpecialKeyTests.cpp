#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimKeyTable.hpp"
#include "VimSpecialKey.hpp"
#include "VimSpecialKeys.hpp"
#include "VimWindowCommand.hpp"
#include "WindowChecks.hpp"

#include <windows.h>

#include <array>
#include <optional>
#include <utility>
#include <variant>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::core::VimWindowCommand;

// 窓が送る鍵を engine の表で引いた窓の命令（表に無ければ値なし）。
[[nodiscard]] std::optional<VimWindowCommand> window_command_sent(WPARAM word)
{
    const auto key = nenenib::ui::win32::vim_window_wait_key(word, true, true);
    if (!key.has_value())
    {
        return std::nullopt;
    }
    if (const auto *const character = std::get_if<nenenib::core::VimCharacter>(&key.value());
        character != nullptr)
    {
        return nenenib::core::vim_window_command_for(character->code);
    }
    const auto *const special = std::get_if<nenenib::core::VimSpecialKey>(&key.value());
    return special != nullptr ? nenenib::core::vim_window_command_for(*special) : std::nullopt;
}

using SentCommand = std::pair<WPARAM, VimWindowCommand>;
constexpr std::array<SentCommand, 11> sent_commands{{
    {'H', VimWindowCommand::left},
    {'J', VimWindowCommand::down},
    {'K', VimWindowCommand::up},
    {'L', VimWindowCommand::right},
    {'N', VimWindowCommand::new_pane},
    {'O', VimWindowCommand::only},
    {'Q', VimWindowCommand::close},
    {'S', VimWindowCommand::split_horizontal},
    {'V', VimWindowCommand::split_vertical},
    {'W', VimWindowCommand::next},
    {'X', VimWindowCommand::exchange},
}};

// `Ctrl-W` の待ちの間の Ctrl の鍵（#2219）。待ちの無いときと、Ctrl だけでない鍵・文字でない鍵は
// 空で、操作の表（保存・コピー・新しいタブ）の道のまま。
void verify_window_wait_keys()
{
    using nenenib::ui::win32::vim_window_wait_key;
    for (const auto &[word, command] : sent_commands)
    {
        expect(window_command_sent(word) == command,
               "a Ctrl key after Ctrl-W reaches the engine as its window command");
        expect(!vim_window_wait_key(word, true, false).has_value(),
               "the same Ctrl key without the wait keeps its own way");
        expect(!vim_window_wait_key(word, false, true).has_value(),
               "a key that is not Ctrl alone keeps its own way during the wait");
    }
    const auto interrupt = vim_window_wait_key('C', true, true);
    expect(interrupt.has_value() && !window_command_sent('C').has_value(),
           "Ctrl-C after Ctrl-W goes to the engine, not to the copy, and names no window command");
    // Windows と重なる鍵（ADR 0210）も、待ちの間は答えに依らず engine へ。
    for (const WPARAM word : {WPARAM{'X'}, WPARAM{'V'}, WPARAM{'A'}, WPARAM{'Y'}, WPARAM{'F'},
                              WPARAM{'O'}, WPARAM{'W'}})
    {
        expect(vim_window_wait_key(word, true, true).has_value(),
               "an overlapping Ctrl key goes to the engine during the wait");
    }
    for (const WPARAM word : {WPARAM{VK_TAB}, WPARAM{VK_F4}, WPARAM{VK_LEFT}, WPARAM{'6'}})
    {
        expect(!vim_window_wait_key(word, true, true).has_value(),
               "only the letter keys are taken during the wait");
    }
}
} // namespace

// Vim モードの仮想キーの表（#1325）。Delete は engine の `<Del>` になり、通常モードの DeleteText
// へは落ちない。Shift+Delete は何も送らない。Backspace と Esc は今のまま、表に無い鍵
// （Insert・文字の鍵）は何も送らない。
void verify_vim_special_keys()
{
    using nenenib::core::VimSpecialKey;
    using nenenib::ui::win32::vim_special_for;
    expect(vim_special_for(VK_DELETE, false) == VimSpecialKey::delete_key,
           "the Delete key is the engine key <Del> in Vim mode");
    expect(vim_special_for(VK_BACK, false) == VimSpecialKey::backspace,
           "the Backspace key stays <BS> in Vim mode");
    expect(vim_special_for(VK_ESCAPE, false) == VimSpecialKey::escape,
           "the Escape key stays <Esc> in Vim mode");
    expect(!vim_special_for(VK_DELETE, true).has_value(),
           "Shift+Delete sends no Vim key (<S-Del> is not <Del>)");
    expect(vim_special_for(VK_LEFT, true) == VimSpecialKey::arrow_left,
           "Shift does not change the other Vim keys");
    expect(!vim_special_for(VK_INSERT, false).has_value(), "the Insert key sends no Vim key");
    expect(!vim_special_for('X', false).has_value(), "a character key is not a special Vim key");
    verify_window_wait_keys();
}
} // namespace nenenib::tests::ui
