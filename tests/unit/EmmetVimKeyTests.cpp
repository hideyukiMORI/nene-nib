// scope `--emmet` の Vim の INSERT の `Ctrl+Y ,`（#2321 の段 2c・ADR 0201 の 2026-12-17 の追補
// 4）。 窓は面の無い INSERT でも Ctrl+Y を engine の Ctrl-y として送り（engine
// は何もしない）、controller は打った鍵の入口で印を 1 つ立て、次に打った `,` だけを `map`
// の表の前で取って F1 と同じ 1 本で 展開する。使う人の `imap <C-y>…`・面の確定・録画・再生・矩形の
// INSERT・engine の鍵の待ちでは 取らず、`,` は字として入る。
#include "CaretMotion.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "ExpandAbbreviation.hpp"
#include "MoveCaret.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <cstddef>
#include <string>
#include <string_view>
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
        applied(editing.controller(), app::ExpandAbbreviation{app::AbbreviationAsk::listed});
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
} // namespace

void verify_emmet_vim_key()
{
    verify_expands();
    verify_comma_stays();
    verify_maps();
    verify_not_taken();
    verify_repeat_and_undo();
}
} // namespace nenenib::tests
