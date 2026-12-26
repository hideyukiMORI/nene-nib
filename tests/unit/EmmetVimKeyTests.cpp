// scope `--emmet` の Vim の INSERT のキー。後半は「Windows に合わせる」の人の Ctrl+E（#2507・D189・
// ADR 0201 の 2026-12-27 の追補）。前半は `Ctrl+Y ,`（#2321 の段 2c・ADR 0201 の 2026-12-17 の追補
// 4）。 窓は面の無い INSERT でも Ctrl+Y を engine の Ctrl-y として送り（engine
// は何もしない）、controller は打った鍵の入口で印を 1 つ立て、次に打った `,` だけを `map`
// の表の前で取って F1 と同じ 1 本で 展開する。使う人の `imap <C-y>…`・面の確定・録画・再生・矩形の
// INSERT・engine の鍵の待ちでは 取らず、`,` は字として入る。
#include "CaretMotion.hpp"
#include "ComposeText.hpp"
#include "Composition.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "ExpandAbbreviation.hpp"
#include "FeatureCosts.hpp"
#include "KeyChord.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OpenDocument.hpp"
#include "OperationBindings.hpp"
#include "OperationKey.hpp"
#include "OperationOrigin.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeysChoice.hpp"
#include "VimMode.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view html_path = "C:\\work\\page.html";

// path の文書を Vim のモードで開く。
void open_vim(Editing &editing, std::string_view path, std::string body)
{
    editing.files().hold_at(std::string(path), Bytes{std::move(body)});
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(path).value()});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

// 窓が送る形（VimKeyPress）で鍵を打つ（打った鍵の入口と `map` の表を通る）。
void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

[[nodiscard]] std::string notice(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

// path の文書 text で keys を打った後の本文。
[[nodiscard]] std::string typed_in(std::string_view path, std::string text, std::string_view keys)
{
    Editing editing;
    open_vim(editing, path, std::move(text));
    pressed(editing, keys);
    return body(editing);
}

// 広げる: HTML・XML・PHP で `Ctrl+Y ,` は F1 と同じ展開。`u` の 1 回で省略記法に戻る。
void verify_expands()
{
    expect(typed_in(html_path, "ul>li*2\n", "A<C-y>,x<Esc>") ==
               "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n",
           "Ctrl+Y then , expands the abbreviation left of the caret in Vim INSERT");
    expect(typed_in("C:\\work\\data.xml", "item\n", "A<C-y>,<Esc>") == "<item></item>\n" &&
               typed_in("C:\\work\\page.php", "p\n", "A<C-y>,<Esc>") == "<p></p>\n",
           "XML and PHP expand with Ctrl+Y ,");
    expect(typed_in(html_path, "ul>li\n", "A<C-y>,<Esc>u") == "ul>li\n",
           "one u brings back the abbreviation expanded with Ctrl+Y ,");
}

// 字として入る: 印の無い `,`・間にほかの鍵・鍵で広げない言語（Markdown は既定オフ）・左に省略記法
// が無い。
void verify_comma_stays()
{
    expect(typed_in(html_path, "p\n", "A,<Esc>") == "p,\n", "a , without Ctrl+Y is a character");
    expect(typed_in(html_path, "p\n", "A<C-y>x,<Esc>") == "px,\n",
           "another key after Ctrl+Y drops the leader");
    expect(typed_in("C:\\work\\note.txt", "p\n", "A<C-y>,<Esc>") == "p,\n" &&
               typed_in("C:\\work\\note.md", "p\n", "A<C-y>,<Esc>") == "p,\n",
           "a language the key does not expand in takes , as a character");
    expect(typed_in(html_path, "div) \n", "A<C-y>,<Esc>") == "div) ,\n",
           "with nothing to expand left of the caret , is typed, not dropped");
    Editing clicked;
    open_vim(clicked, html_path, "p\n");
    pressed(clicked, "A<C-y>");
    applied(clicked.controller(),
            app::MoveCaret{core::CaretMotion::line_end, core::SelectionAnchoring::collapse});
    pressed(clicked, ",<Esc>");
    expect(body(clicked) == "p,\n", "a user operation between Ctrl+Y and , drops the leader");
}

// `map`: `imap <C-y>…` を書いた人はその `map` が勝つ。`,` で始まる `map` は直前が Ctrl+Y のときだけ
// Emmet が先。
void verify_maps()
{
    Editing mapped;
    open_vim(mapped, html_path, "p\np\n");
    static_cast<void>(run_ex(mapped.controller(), "inoremap <C-y>x X"));
    pressed(mapped, "A<C-y>x<Esc>jA<C-y>,<Esc>");
    expect(body(mapped) == "pX\np,\n", "a user's imap starting with <C-y> wins over Emmet");
    Editing comma;
    open_vim(comma, html_path, "p\np\n");
    static_cast<void>(run_ex(comma.controller(), "inoremap ,, Z"));
    pressed(comma, "A,,<Esc>jA<C-y>,<Esc>");
    expect(body(comma) == "pZ\n<p></p>\n", "after Ctrl+Y the , expands before a ,, mapping");
}

// 取らない場面: 補完の面の確定・engine の鍵の待ち・矩形の INSERT・録画（1 行知らせる）。
void verify_not_taken()
{
    expect(typed_in(html_path, "para\np\n", "jA<C-n><C-y>,<Esc>") == "para\npara,\n",
           "Ctrl+Y that accepts the completion sets no leader");
    expect(typed_in(html_path, "p\n", "A<C-r><C-y>,<Esc>") == "p,\n",
           "Ctrl+Y read by Ctrl-R sets no leader");
    expect(typed_in(html_path, "p\np\n", "<C-v>jA<C-y>,<Esc>") == "p,\np,\n",
           "block INSERT takes , as a character on every line");
    Editing recording;
    open_vim(recording, html_path, "p\np\n");
    pressed(recording, "qaA<C-y>,");
    const std::string said = notice(recording);
    pressed(recording, "<Esc>jq@a");
    expect(said == "マクロの記録中は Emmet の省略記法を展開しません" &&
               body(recording) == "p,\np,\n",
           "while recording , is a character with one line of notice, and the replay matches");
}

// `.` は展開を繰り返さず、`.` と `u` は F1 の展開と同じ。
[[nodiscard]] std::pair<std::string, std::string> repeated(bool by_key)
{
    Editing editing;
    open_vim(editing, html_path, "ul>li*2\n");
    if (by_key)
    {
        pressed(editing, "A<C-y>,");
    }
    else
    {
        pressed(editing, "A");
        applied(editing.controller(), app::ExpandAbbreviation{});
    }
    pressed(editing, "x<Esc>.");
    std::string dotted = body(editing);
    pressed(editing, "uu");
    return {std::move(dotted), body(editing)};
}

void verify_repeat_and_undo()
{
    expect(repeated(true) == repeated(false),
           ". and u after Ctrl+Y , do what they do after the F1 expansion");
}

// ------------------------------------------------- 「Windows に合わせる」の INSERT の
// Ctrl+E（#2507）

[[nodiscard]] core::EditorSettings answered(core::VimKeysChoice choice)
{
    auto settings = core::default_editor_settings();
    settings.vim_keys = choice;
    return settings;
}

// 窓の press_key と同じ順: 操作の表を引き、controller
// が取ると答えたときだけキーの意図を送る。取った ら真。
bool control_e(Editing &editing)
{
    auto &controller = editing.controller();
    const auto operation =
        core::operation_for(core::KeyChord{true, false, core::OperationKey::e}, core::EditMode::vim,
                            controller.vim_keys_in_effect(), controller.vim_state().mode);
    if (operation != core::EditorOperation::expand_abbreviation ||
        !controller.takes_operation_key(operation.value()))
    {
        return false;
    }
    applied(controller, app::ExpandAbbreviation{app::OperationOrigin::key});
    return true;
}

// settings で開いた文書で keys の 1 つ目を打ち、Ctrl+E の後に 2 つ目を打った本文。
[[nodiscard]] std::string with_control_e(const core::EditorSettings &settings,
                                         std::string_view path, std::string text,
                                         std::pair<std::string_view, std::string_view> keys)
{
    Editing editing(SettingsReading{settings});
    open_vim(editing, path, std::move(text));
    pressed(editing, keys.first);
    static_cast<void>(control_e(editing));
    pressed(editing, keys.second);
    return body(editing);
}

void verify_windows_key_expands()
{
    const auto windows = answered(core::VimKeysChoice::windows);
    expect(with_control_e(windows, html_path, "ul>li*2\n", {"A", "x<Esc>"}) ==
               "<ul>\n\t<li>x</li>\n\t<li></li>\n</ul>\n",
           "Ctrl+E expands in INSERT on the Windows side");
    expect(with_control_e(windows, "C:\\work\\data.xml", "item\n", {"A", "<Esc>"}) ==
               "<item></item>\n",
           "XML expands with Ctrl+E too");
    expect(with_control_e(windows, html_path, "ul>li\n", {"A", "<Esc>u"}) == "ul>li\n",
           "one u brings back the abbreviation expanded with Ctrl+E");
    // REPLACE は `Ctrl+Y ,` と同じ結果。
    Editing replaced;
    open_vim(replaced, html_path, "p x\n");
    pressed(replaced, "lR<C-y>,<Esc>");
    expect(with_control_e(windows, html_path, "p x\n", {"lR", "<Esc>"}) == body(replaced),
           "REPLACE does what Ctrl+Y , does");
}

// 取らない場面では、本文も知らせも変えない。
void verify_windows_key_stays_quiet()
{
    using Row = std::tuple<std::string_view, std::string_view, bool, const char *>;
    constexpr std::array<Row, 7> rows{{
        {html_path, "", false, "NORMAL"},
        {html_path, "v", false, "VISUAL"},
        {html_path, "A<C-r>", false, "the wait of Ctrl-R"},
        {html_path, "<C-v>A", false, "block INSERT"},
        {"C:\\work\\note.txt", "A", false, "a language outside the table"},
        {"C:\\work\\note.md", "A", false, "Markdown while it is off"},
        {html_path, "A ) ", true, "nothing to expand"},
    }};
    for (const auto &[path, keys, taken, where] : rows)
    {
        Editing editing(SettingsReading{answered(core::VimKeysChoice::windows)});
        open_vim(editing, path, "p\np\n");
        pressed(editing, keys);
        const std::string before = body(editing);
        const bool took = control_e(editing);
        expect(body(editing) == before && notice(editing).empty() && took == taken, where);
    }
    const auto off = core::feature_set(answered(core::VimKeysChoice::windows),
                                       core::EditorFeature::emmet, false);
    expect(with_control_e(off, html_path, "p\n", {"A", "<Esc>"}) == "p\n",
           "features=no_emmet turns the key off");
    for (const auto choice : {core::VimKeysChoice::ask, core::VimKeysChoice::vim})
    {
        expect(with_control_e(answered(choice), html_path, "p\n", {"A", "<Esc>"}) == "p\n",
               "the Vim side keeps Ctrl+E");
    }
}

// 補完の一覧と変換中は取らない。録画中は `Ctrl+Y ,` と同じく 1
// 行知らせて広げず、再生と食い違わない。
void verify_windows_key_waits()
{
    const SettingsReading windows{answered(core::VimKeysChoice::windows)};
    Editing listed(windows);
    open_vim(listed, html_path, "para\np\n");
    pressed(listed, "jA<C-n>");
    expect(listed.controller().completion_active() && !control_e(listed),
           "the completion list keeps Ctrl+E");
    pressed(listed, "<C-e>");
    expect(!listed.controller().completion_active() && body(listed) == "para\np\n" &&
               control_e(listed) && body(listed) == "para\n<p></p>\n",
           "Ctrl+E closes the list first and expands the next time");
    Editing composing(windows);
    open_vim(composing, html_path, "p\n");
    pressed(composing, "A");
    applied(composing.controller(), app::ComposeText{core::Composition{"あ", {}, core::Offset{0}}});
    expect(!control_e(composing) && composing.controller().is_composing(),
           "a composition keeps Ctrl+E out");
    Editing recording(windows);
    open_vim(recording, html_path, "p\np\n");
    pressed(recording, "qaA");
    static_cast<void>(control_e(recording));
    const std::string said = notice(recording);
    pressed(recording, "<Esc>jq@a");
    expect(said == "マクロの記録中は Emmet の省略記法を展開しません" && body(recording) == "p\np\n",
           "while recording Ctrl+E tells one line, and the replay matches");
}

// `.` と `u` は `Ctrl+Y ,` の展開と同じ。
void verify_windows_key_repeats()
{
    Editing editing(SettingsReading{answered(core::VimKeysChoice::windows)});
    open_vim(editing, html_path, "ul>li*2\n");
    pressed(editing, "A");
    static_cast<void>(control_e(editing));
    pressed(editing, "x<Esc>.");
    std::string dotted = body(editing);
    pressed(editing, "uu");
    expect(std::pair{std::move(dotted), body(editing)} == repeated(true),
           ". and u after Ctrl+E do what they do after Ctrl+Y ,");
}
} // namespace

void verify_emmet_vim_key()
{
    verify_expands();
    verify_comma_stays();
    verify_maps();
    verify_not_taken();
    verify_repeat_and_undo();
    verify_windows_key_expands();
    verify_windows_key_stays_quiet();
    verify_windows_key_waits();
    verify_windows_key_repeats();
}
} // namespace nenenib::tests
