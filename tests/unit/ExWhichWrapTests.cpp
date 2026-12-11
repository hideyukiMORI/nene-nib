// `:set whichwrap`（#2213 の段 1）の単体テスト。scope `--ex-settings` の verify_ex_settings が呼ぶ
// （ExSettingsTests.cpp が CNF-014 の 3,000 行に届いたので分けた）。
#include "Appearance.hpp"
#include "DisplayText.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "Scopes.hpp"
#include "ScriptedSettings.hpp"
#include "TestSupport.hpp"
#include "VimAction.hpp"
#include "VimKey.hpp"
#include "VimKeyTable.hpp"
#include "VimTestSupport.hpp"
#include "VimWhichWrap.hpp"
#include "VimWrapKey.hpp"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using nenenib::core::Appearance;

// `:set whichwrap` の形（#2213）。前の値・打った形・Vim 9.1 が置いた値（空の optional は断り）。
// 値は Vim 9.1 の実測（`D:/NeNeNib/scripts/20261207/2213/p1.vim` `p2.vim` の `set ww?` の答え）。
using WhichWrapForm =
    std::tuple<std::string_view, std::string_view, std::optional<std::string_view>>;
constexpr std::array<WhichWrapForm, 44> which_wrap_forms{{
    {"b,s", "set ww=b,s,h,l,<,>,~,[,]", "b,s,h,l,<,>,~,[,]"},
    {"b,s", "set ww=s,b", "s,b"},
    {"b,s", "set ww=b,b", "b"},
    {"b,s", "set ww=b,,s", "b,,s"},
    {"b,s", "set ww=bs", "bs"},
    {"b,s", "set ww=b,z", std::nullopt},
    {"b,s", "set ww=,b", ",b"},
    {"b,s", "set ww=", ""},
    {"b,s", "set ww+=h", "b,s,h"},
    {"b,s,h", "set ww+=b", "s,h,b"},
    {"s,h,b", "set ww+=h,l", "s,b,h,l"},
    {"s,b,h,l", "set ww-=b", "s,h,l"},
    {"s,h,l", "set ww-=s,h", "l"},
    {"l", "set ww^=<", "<,l"},
    {"<,l", "set ww&", "b,s"},
    {"b,s", "set ww+=x", std::nullopt},
    {"b,s", "set ww-=x", "b,s"},
    {"b,s", "set ww=B", std::nullopt},
    {"b,s", "set ww=b\\,s", "b,s"},
    {"b,s", "set ww:h", "h"},
    {"h", "set ww&vim", "b,s"},
    {"b,s", "set ww&vi", ""},
    {"h,l", "set ww^=h", "h,l"},
    {"h,l", "set ww+=l,h", "l,h"},
    {"hl", "set ww+=h", "hl,h"},
    {"hl", "set ww-=h", "hl"},
    {"b,s", "set ww-=s,b", "b,s"},
    {"b,", "set ww+=h", "b,h"},
    {"b,", "set ww^=h", "h,b,"},
    {",", "set ww+=h", ",,h"},
    {"h,,l", "set ww-=h", ",l"},
    {"b,s", "set ww+=,", "b,s,,"},
    {"b,s", "set ww==b", std::nullopt},
    {"b,s", "set whichwrap-=b,s", ""},
    {"b,s", "set ww!", std::nullopt},
    {"b,s", "set noww", std::nullopt},
    // 空の値へ足す・空を足す・`<`・末尾の `\`・名前の続き（D:/NeNeNib/temp/2275/seat-c/ww.vim）。
    {"", "set ww+=h", "h"},
    {"", "set ww^=h", "h"},
    {"b,s", "set ww+=", "b,s"},
    {"b,s", "set ww^=", "b,s"},
    {"h,l", "set ww<", "h,l"},
    {"b,s", "set ww=b\\", std::nullopt},
    {"b,s", "set wwx", std::nullopt},
    {"b,s", "set whichwrapx", std::nullopt},
}};

void verify_ex_set_which_wrap_forms()
{
    const auto defaults = core::default_editor_settings();
    for (const auto &[current, text, placed] : which_wrap_forms)
    {
        core::ExWindowState window{Appearance::dark};
        window.whichwrap = current;
        const auto answer = core::evaluate_ex(text, defaults, window);
        const std::string name = std::string(current) + " | " + std::string(text);
        if (!placed.has_value())
        {
            expect(!answer.has_value(), (name + " is refused as Vim does").c_str());
            continue;
        }
        const std::string wanted(placed.value());
        expect(answer.has_value() && answer.value().whichwrap == std::optional{wanted} &&
                   answer.value().message.text() == "whichwrap=" + wanted,
               (name + " places the value Vim placed").c_str());
    }
}

// `:set ww+=h` は設定に置いて保存する（settings.v8・ADR 0196 の 2026-12-09 の追補）。問いは置いた
// 値を答え、行頭の h が前の行へ移る（#2213）。
void verify_ex_set_which_wrap_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    open_vim_document(editor, "abc\ndef");
    const auto writes = editor.settings().writes();
    vim_replay(controller, "jh");
    expect(caret_at(controller.frame(), 2, 1), "h stops at the line start by default");
    static_cast<void>(run_ex(controller, "set ww+=h"));
    const auto asked = run_ex(controller, "set ww?");
    expect(editor.settings().writes() == writes + 1 && asked.command_message.has_value() &&
               asked.command_message.value().text() == "whichwrap=b,s,h" &&
               editor.settings().written().value_or(core::default_editor_settings()).whichwrap ==
                   "b,s,h",
           "set ww+=h saves the setting once");
    vim_replay(controller, "h");
    expect(caret_at(controller.frame(), 1, 3), "h wraps to the previous line end");
}

// 'whichwrap' の左右の文字の鍵（`h` `l` `<Space>`）は、鍵の表の行が止まる / またぐの組の
// どちらかの側にあり、旗で組の側が替わる。表の行をほかの動作に書き換えると旗が黙って効かなく
// なるので、ここで縛る（#2213 の 2 回目のレビュー n1）。
void verify_which_wrap_horizontal_keys()
{
    constexpr std::array<std::pair<core::VimAction, core::VimAction>, 2> pairs{{
        {core::VimAction::move_left, core::VimAction::space_left},
        {core::VimAction::move_right, core::VimAction::space_right},
    }};
    for (const char32_t key : {U'h', U'l', U' '})
    {
        const core::VimKey pressed{core::VimCharacter{key}};
        const auto stopped = core::vim_horizontal_action_for(pressed, core::vim_which_wrap_of(""));
        const auto wrapping =
            core::vim_horizontal_action_for(pressed, core::vim_which_wrap_of("h,l,s"));
        bool paired = false;
        for (const auto &[stop, wrap] : pairs)
        {
            paired = paired || (stopped == std::optional{stop} && wrapping == std::optional{wrap});
        }
        expect(paired, "each horizontal key's row is a side of a stop / wrap pair");
    }
}

} // namespace

void verify_ex_which_wrap()
{
    verify_ex_set_which_wrap_forms();
    verify_which_wrap_horizontal_keys();
    const auto defaults = core::default_editor_settings();
    // Vim 9.1 は `E539: Illegal character <z>: ww=b,z`。字と打った形を添えないのは残す違い
    // （ExFailure は値を持たない・ADR 0022 の 2026-12-07 の追補の決定 5・手引きの 03-vim）。
    const auto illegal = core::evaluate_ex("set ww=b,z", defaults, Appearance::dark);
    expect(!illegal.has_value() &&
               core::ex_failure_message(illegal.error()).text() == "E539: Illegal character",
           "an illegal flag is E539");
    core::ExWindowState window{Appearance::dark};
    window.whichwrap = "h,l";
    for (const auto text : {"set ww?", "set ww", "set whichwrap?", "set noww?", "set invww?"})
    {
        const auto asked = core::evaluate_ex(text, defaults, window);
        expect(asked.has_value() && !asked.value().whichwrap.has_value() &&
                   asked.value().message.text() == "whichwrap=h,l",
               (std::string(text) + " answers the current value").c_str());
    }
    const auto both = core::evaluate_ex("set ww=h ww+=l", defaults, Appearance::dark);
    expect(both.has_value() && both.value().whichwrap == std::optional{std::string("h,l")},
           "the second argument adds to the value the first one placed");
    expect(core::vim_which_wrap_of("b,s") == core::vim_default_which_wrap &&
               core::vim_wraps(core::vim_which_wrap_of("hl"), core::VimWrapKey::l) &&
               !core::vim_wraps(core::vim_default_which_wrap, core::VimWrapKey::h),
           "the flags are read from the text");
    verify_ex_set_which_wrap_controller();
}
} // namespace nenenib::tests
