// `:set softtabstop`（#1991 の段 B・ADR 0196 の 2026-12-10 の追補の決定 1）の単体テスト。scope
// `--ex-settings` の verify_ex_settings が呼ぶ（ExSettingsTests.cpp が CNF-014 の 3,000
// 行に近い）。 INSERT の `<Tab>` `<BS>` の振る舞いは oracle の fixture（`soft-tab-*`）が縛る。
#include "Appearance.hpp"
#include "DisplayText.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "Scopes.hpp"
#include "ScriptedSettings.hpp"
#include "Selection.hpp"
#include "SettingsFailure.hpp"
#include "SettingsIssue.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "VimEditorView.hpp"
#include "VimEffect.hpp"
#include "VimIndent.hpp"
#include "VimKey.hpp"
#include "VimNoEffect.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRemoveRange.hpp"
#include "VimRepeatFailure.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimTestSupport.hpp"
#include "VimViewport.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;

// 答えが置いた 'softtabstop'。断られたか、置かなかったら値なし。
[[nodiscard]] std::optional<std::int32_t> soft_tab_of(std::string_view text,
                                                      const core::ExWindowState &window)
{
    const auto answer = core::evaluate_ex(text, core::default_editor_settings(), window);
    if (!answer.has_value())
    {
        return std::nullopt;
    }
    return answer.value().indent.transform([](const core::VimIndent &indent)
                                           { return indent.soft_tab_stop; });
}

void verify_ex_set_soft_tab_forms()
{
    const core::ExWindowState plain{Appearance::dark};
    expect(soft_tab_of("set sts=4", plain) == std::optional<std::int32_t>{4} &&
               soft_tab_of("set softtabstop=-1", plain) == std::optional<std::int32_t>{-1} &&
               soft_tab_of("set sts:3", plain) == std::optional<std::int32_t>{3} &&
               soft_tab_of("set sts=0x10", plain) == std::optional<std::int32_t>{16},
           "set sts= places the value, negative included");
    core::ExWindowState three{Appearance::dark};
    three.indent.soft_tab_stop = 3;
    expect(soft_tab_of("set sts+=2", three) == std::optional<std::int32_t>{5} &&
               soft_tab_of("set sts-=5", three) == std::optional<std::int32_t>{-2} &&
               soft_tab_of("set sts^=2", three) == std::optional<std::int32_t>{6} &&
               soft_tab_of("set sts&", three) == std::optional<std::int32_t>{0} &&
               soft_tab_of("set sts<", three) == std::optional<std::int32_t>{3},
           "+= -= ^= & and < read the current softtabstop (^= multiplies, as Vim 9.1 does)");
    const auto defaults = core::default_editor_settings();
    for (const auto text : {"set sts?", "set sts", "set softtabstop?"})
    {
        const auto asked = core::evaluate_ex(text, defaults, three);
        expect(asked.has_value() && !asked.value().indent.has_value() &&
                   asked.value().message.text() == "softtabstop=3",
               (std::string(text) + " answers the current value").c_str());
    }
    for (const auto text : {"set sts=abc", "set sts=", "set sts=4x", "set sts=2147483648",
                            "set sts+=x", "set sts!", "set nosts", "set invsts"})
    {
        expect(!core::evaluate_ex(text, defaults, three).has_value(),
               (std::string(text) + " is refused").c_str());
    }
}

// `:set sts=4 et` は設定に置いて 1 回だけ保存し、INSERT の Tab と BS が 4
// 桁で動く。保存できなければ 断って値を変えない（ADR 0196 の 2026-12-09 の追補の決定 2）。
void verify_ex_set_soft_tab_controller()
{
    Editing editor;
    auto &controller = editor.controller();
    open_vim_document(editor, "a");
    const auto writes = editor.settings().writes();
    static_cast<void>(run_ex(controller, "set sts=4 et"));
    expect(editor.settings().writes() == writes + 1 &&
               editor.settings().written().value_or(core::default_editor_settings()).indent ==
                   core::VimIndent{.expand_tab = true, .soft_tab_stop = 4},
           "set sts=4 et saves the setting once");
    vim_replay(controller, "A<Tab><Tab><BS>x<Esc>");
    expect(whole_vim_body(controller) == "a   x", "Tab fills to the softtabstop and BS goes back");
    editor.settings().fail(app::SettingsIssue{app::SettingsFailure::unwritable});
    static_cast<void>(run_ex(controller, "set sts=2"));
    const auto kept = run_ex(controller, "set sts?");
    expect(kept.command_message.has_value() &&
               kept.command_message.value().text() == "softtabstop=4",
           "a softtabstop that cannot be saved changes nothing");
}
// 本文の末尾にキャレットを置いた core の view（効果は本文へ写さない）。view は本文と選択を
// 参照で持つので、選択は呼び出し元が持つ。
[[nodiscard]] core::VimEditorView soft_tab_view(const core::TextBuffer &text,
                                                const core::Selection &end, std::size_t limit)
{
    core::VimEditorView view{text, end,
                             core::VimViewport{core::LineNumber{1}, vim_visible_lines, 0}};
    view.document_limit = limit;
    view.indent = core::VimIndent{.expand_tab = false, .soft_tab_stop = 4};
    return view;
}

// 打った空白の印は、組み立て中の入力を捨てる割り込み（vim_interrupted）で消える。消えた後の
// `<BS>` は 'softtabstop' の枝で止まりまで消す（Vim の inserted_space は start_arrow で下りる・
// #1991 のレビュー m1）。
void verify_soft_tab_space_mark_interrupted()
{
    const core::TextBuffer typed = buffer_of("a  ");
    const core::Selection end = core::collapsed_at(core::Offset{typed.size_bytes()});
    const core::VimEditorView view = soft_tab_view(typed, end, typed.size_bytes() + 64);
    core::VimState state = empty_vim_state();
    for (const core::VimKey &key : vim_keys_of("A  "))
    {
        state = core::vim_step(state, view, key).next;
    }
    const auto erased = [&](const core::VimState &before)
    {
        const auto step = core::vim_step(before, view, vim_keys_of("<BS>").front());
        const auto *const removed = std::get_if<core::VimRemoveRange>(&step.effect);
        return removed == nullptr ? std::size_t{0}
                                  : removed->range.end.value - removed->range.begin.value;
    };
    expect(erased(state) == 1, "BS after a typed space erases one space");
    expect(erased(core::vim_interrupted(state)) == 2,
           "BS after an interruption forgets the typed space and erases to the softtabstop");
}

// 空白で埋める `<Tab>` は文書の上限を超えない（`<C-t>` の count_room と同じ・レビュー m4）。
// ちょうど上限まで埋める Tab は通り、1 バイトでも越える Tab は何も入れない。`noexpandtab` の
// 畳みも、空白で埋め直す `<BS>` も同じ。
void verify_soft_tab_document_limit()
{
    const auto tabbed = [](std::string_view body, bool expand, std::size_t limit)
    {
        const core::TextBuffer text = buffer_of(body);
        const core::Selection end = core::collapsed_at(core::Offset{text.size_bytes()});
        core::VimEditorView view = soft_tab_view(text, end, limit);
        view.indent.expand_tab = expand;
        core::VimState state = empty_vim_state();
        core::VimEffect effect{core::VimNoEffect{}};
        for (const core::VimKey &key : vim_keys_of("A<Tab>"))
        {
            auto step = core::vim_step(state, view, key);
            state = step.next;
            effect = step.effect;
        }
        return !std::holds_alternative<core::VimNoEffect>(effect);
    };
    // "a" の桁 1 から止まり 4 までは 3 バイト。"ab  " の桁 4 から止まり 8 までは 4 バイト。
    expect(tabbed("a", true, 4) && !tabbed("a", true, 3),
           "an expandtab Tab fills up to the document limit and not one byte past it");
    expect(tabbed("ab  ", false, 8) && !tabbed("ab  ", false, 7),
           "a noexpandtab Tab folds up to the document limit and not one byte past it");
    // "a<Tab>" の `<BS>` は Tab（1 バイト）を消して桁 4 まで空白 3 つで埋め直す（2 バイト増える）。
    const core::TextBuffer tab = buffer_of("a\t");
    const core::Selection end = core::collapsed_at(core::Offset{tab.size_bytes()});
    const auto erased = [&](std::size_t limit)
    {
        const core::VimEditorView view = soft_tab_view(tab, end, limit);
        core::VimStep step{empty_vim_state(), core::VimNoEffect{}};
        for (const core::VimKey &key : vim_keys_of("A<BS>"))
        {
            step = core::vim_step(step.next, view, key);
        }
        return !std::holds_alternative<core::VimNoEffect>(step.effect);
    };
    expect(erased(tab.size_bytes() + 2) && !erased(tab.size_bytes() + 1),
           "BS refills with spaces up to the document limit and not one byte past it");
}

// `<C-r>` の本文は Tab と改行で切り、その間の連なりは 1 切れにまとめる（本文の写しを編集する
// 回数は Tab と改行の数に比例する・レビュー 2 回目の m2）。時計は読まず、切れの数で縛る。
void verify_register_typed_pieces()
{
    std::string body;
    std::size_t breaks = 0;
    for (std::size_t round = 0; round < 20; ++round)
    {
        body.append(2'000, 'x');
        body.push_back(round % 4 == 0 ? '\n' : '\t');
        ++breaks;
    }
    body.append("\t\t\n");
    breaks += 3;
    const auto pieces = core::vim_register_typed_pieces(body);
    std::string joined;
    for (const std::string_view piece : pieces)
    {
        joined.append(piece);
    }
    expect(joined == body, "the pieces join back to the register text");
    expect(pieces.size() == 20 + breaks,
           "a 40,000 character register is entered in as many pieces as its runs, tabs and "
           "line breaks, not one per character");
    expect(core::vim_register_typed_pieces("").empty() &&
               core::vim_register_typed_pieces("abc").size() == 1,
           "an empty register has no pieces and a register without breaks has one");
}

// `<C-r>` の Tab が文書の上限を越えるなら何も入れず、ほかの上限と同じく too_large で断る
// （レビュー 2 回目の n2）。
void verify_register_tab_document_limit()
{
    const core::TextBuffer text = buffer_of("a");
    const core::Selection end = core::collapsed_at(core::Offset{text.size_bytes()});
    const auto refused = [&](std::size_t limit)
    {
        core::VimEditorView view = soft_tab_view(text, end, limit);
        view.indent.expand_tab = true;
        core::VimState state =
            core::vim_resting_state(core::VimRegister{"\tx", core::VimRegisterKind::characters});
        core::VimStep step{state, core::VimNoEffect{}};
        for (const core::VimKey &key : vim_keys_of("A<C-r>\""))
        {
            step = core::vim_step(step.next, view, key);
        }
        return step.failure == std::optional{core::VimRepeatFailure::too_large} &&
               std::holds_alternative<core::VimNoEffect>(step.effect);
    };
    expect(!refused(64), "a register Tab within the document limit is entered");
    expect(refused(3), "a register Tab past the document limit enters nothing and is refused");
}
} // namespace

void verify_ex_soft_tab()
{
    verify_ex_set_soft_tab_forms();
    verify_ex_set_soft_tab_controller();
    verify_soft_tab_space_mark_interrupted();
    verify_soft_tab_document_limit();
    verify_register_typed_pieces();
    verify_register_tab_document_limit();
}
} // namespace nenenib::tests
