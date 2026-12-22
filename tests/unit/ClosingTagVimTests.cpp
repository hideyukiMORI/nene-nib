// scope `--closing-tag` の Vim の INSERT の筋（#2128 の段 4・#2429・ADR 0209 の段 4
// の追補・D181）。 窓が送る形（VimKeyPress）で鍵を打ち、閉じタグが鍵の列（`<C-g>u` 字
// `<C-g>U<Left>`… `<C-g>u`）と して engine に流れる事を、本文・キャレット・undo・`.`・録画と
// `@a`・`:normal!`・`inoremap`・ IME の確定・言語サーバーの順・字句器を通した回数で見る。OS
// のクリップボードには触らない。
#include "ClosingTagClose.hpp"
#include "ClosingTagInsert.hpp"
#include "ClosingTagName.hpp"
#include "ClosingTagVimKeys.hpp"
#include "CommitText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenDocument.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view html_path = "C:\\work\\page.html";
constexpr std::string_view xml_path = "C:\\work\\data.xml";
constexpr std::string_view markdown_path = "C:\\work\\note.md";

[[nodiscard]] SettingsReading with_close_tag(bool on)
{
    return SettingsReading{std::optional<core::EditorSettings>{
        core::feature_set(core::default_editor_settings(), core::EditorFeature::close_tag, on)}};
}

// path の文書 body を Vim のモードで開く（キャレットは文書の頭）。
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
        applied(editing.controller(), app::VimKeyPress{key});
    }
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

// path の文書 text で keys を打った後の本文。
[[nodiscard]] std::string typed_in(bool on, std::string_view path, std::string text,
                                   std::string_view keys)
{
    Editing editing(with_close_tag(on));
    open_vim(editing, path, std::move(text));
    pressed(editing, keys);
    return body(editing);
}

[[nodiscard]] std::string macro_of(Editing &editing, char32_t name)
{
    const core::VimState &vim = editing.controller().vim_state();
    return vim.registers.registers.at(core::vim_register_index(name).value_or(0)).value().text;
}

// 鍵の列の形（core の純関数）: `>` の閉じタグは Vim の 1 文字ごとに `<C-g>U<Left>`、`</` の名前は
// 戻らない。結合文字は 1 文字に数える。
void verify_keys()
{
    const auto expected = [](std::string_view keys) { return vim_keys_of(keys); };
    expect(core::closing_tag_vim_keys(core::ClosingTagInsert{core::ClosingTagClose{"</b>"}}) ==
               expected("<C-g>u</b><C-g>U<Left><C-g>U<Left><C-g>U<Left><C-g>U<Left><C-g>u"),
           "a closing tag goes in and the caret walks back over it with <C-g>U<Left>");
    expect(core::closing_tag_vim_keys(core::ClosingTagInsert{core::ClosingTagName{"ul>"}}) ==
               expected("<C-g>uul><C-g>u"),
           "a filled name leaves the caret after it");
    expect(core::closing_tag_vim_keys(core::ClosingTagInsert{core::ClosingTagClose{"</e\xCC\x81>"}})
                   .size() == 2U + 5U + (3U * 4U) + 2U,
           "a combining mark is part of the character <Left> walks over");
}

// 本文とキャレット（打った後に `x` を打って見る）。
void verify_rows()
{
    expect(typed_in(true, html_path, "\n", "i<div>x<Esc>") == "<div>x</div>\n",
           "<div> typed in Vim INSERT closes the tag and the caret stays between the tags");
    expect(typed_in(true, html_path, "<ul>\n", "A</x<Esc>") == "<ul></ul>x\n",
           "</ fills the name and the caret goes after it");
    expect(typed_in(true, html_path, "<div><>\n", "$i/x<Esc>") == "<div></divx>\n",
           "a > after the caret is used and only the name is filled");
    expect(typed_in(true, html_path, "hello\n", "i<b>x<Esc>") == "<b>x</b>hello\n",
           "the tag closes even with characters after the caret (D181)");
    expect(typed_in(true, xml_path, "\n", "i<e\xCC\x81>x<Esc>") == "<e\xCC\x81>x</e\xCC\x81>\n",
           "a name with a combining mark puts the caret right before the closing tag");
    expect(typed_in(true, html_path, "\n", "i<br>x<Esc>") == "<br>x\n" &&
               typed_in(true, html_path, "\n", "i<a href=\"x>\"<Esc>") == "<a href=\"x>\"\n",
           "void elements and a > inside quotes add nothing");
    expect(typed_in(false, html_path, "\n", "i<div>x</<Esc>") == "<div>x</\n" &&
               typed_in(true, markdown_path, "\n", "i<div>x</<Esc>") == "<div>x</\n",
           "with no_closetag or in Markdown Vim INSERT types > and / as before");
    expect(typed_in(true, html_path, "\n", "i<div><Esc>") == "<div></div>\n" &&
               typed_in(true, html_path, "\n", "i<div><Esc>ix<Esc>") == "<divx></div>\n",
           "after <Esc> the caret is on the typed > (Vim's <Esc> steps back one)");
}

// undo（D181 の 2・採用案 §4.3 の案 U1）: 閉じタグの前と後ろで単位を切る。
void verify_undo()
{
    const auto undone = [](std::string_view keys) { return typed_in(true, html_path, "\n", keys); };
    expect(undone("i<div>hi<Esc>u") == "<div></div>\n", "the first u takes the text after the tag");
    expect(undone("i<div>hi<Esc>uu") == "<div>\n", "the second u takes the closing tag");
    expect(undone("i<div>hi<Esc>uuu") == "\n", "the third u takes the typed <div>");
    expect(undone("i<div><Esc>u") == "<div>\n" && undone("i<div><Esc>uu") == "\n",
           "with nothing typed after the tag two u empty the line");
    expect(typed_in(true, html_path, "<ul>\n", "A</<Esc>u") == "<ul></\n",
           "u after </ takes only the filled name");
    expect(undone("i<div>hi<Esc>uuu<C-r><C-r><C-r>") == "<div>hi</div>\n",
           "<C-r> brings the three units back");
}

// `.`（D181 の 1）: 打ったときと同じ本文とキャレット。再生では判定を走らせないので、録った後で
// closetag を切っても同じ。
void verify_dot()
{
    Editing editing;
    open_vim(editing, html_path, "a\nb\n");
    pressed(editing, "o<li><Esc>j.");
    expect(body(editing) == "a\n<li></li>\nb\n<li></li>\n",
           ". repeats the insert with its closing tag, not twice");
    expect(caret_at(editing.controller().frame(), 4U, 4U),
           "after . the caret is on the > of <li> as after typing");
    static_cast<void>(run_ex(editing.controller(), "set noclosetag"));
    pressed(editing, "j.");
    expect(body(editing) == "a\n<li></li>\nb\n<li></li>\n<li></li>\n",
           ". gives the same text after closetag is switched off");
}

// `".`（#769・#2429）: 閉じタグは鍵の列（案 A）で入るので、`".` は Vim に同じ鍵の列を流したときと
// 同じ鍵（`<C-g>u` は残らず `<C-g>U<Left>` は残る）。`".p` と `<C-r>.` と `.` は鍵を流し直し、
// 判定は走らない（Vim 9.1 の実測・D:/NeNeNib/scripts/20261222/2429-closing-tag-dot/）。
void verify_last_insert()
{
    const auto after = [](std::string_view keys)
    {
        Editing editing;
        open_vim(editing, html_path, "a\nb\n");
        pressed(editing, keys);
        const auto &frame = editing.controller().frame();
        return std::pair{body(editing), frame};
    };
    Editing typed;
    open_vim(typed, html_path, "a\nb\n");
    pressed(typed, "i<div><Esc>");
    const auto &inserted = typed.controller().vim_state().last_insert;
    expect(inserted != nullptr &&
               *inserted == vim_keys_of("<div></div><C-g>U<Left><C-g>U<Left><C-g>U<Left>"
                                        "<C-g>U<Left><C-g>U<Left><C-g>U<Left>"),
           "\". holds the closing tag as Vim holds the same keys");
    const auto put = after("i<div><Esc>j\".p");
    expect(put.first == "<div></div>a\nb<div></div>\n" && caret_at(put.second, 2U, 6U),
           "\".p types the keys again without a second closing tag");
    const auto read = after("i<div>hi<Esc>jA<C-r>.x<Esc>");
    expect(read.first == "<div>hi</div>a\nb<div>hix</div>\n" && caret_at(read.second, 2U, 9U),
           "<C-r>. leaves the caret before the closing tag as Vim does");
    const auto dot = after("i<div><Esc>j.");
    expect(dot.first == "<div></div>a\n<div></div>b\n" && caret_at(dot.second, 2U, 5U),
           ". after i<div> inserts one closing tag");
}

// 録画（D181 の 1）: 自動で入った字は字で録る。`@a` は録った字をそのまま流し、判定を走らせない。
void verify_macro()
{
    Editing editing;
    open_vim(editing, html_path, "a\n");
    pressed(editing, "qao<li>item<Esc>q");
    const std::string recorded = macro_of(editing, U'a');
    expect(recorded.find("\x07u</li>\x07U") != std::string::npos &&
               recorded.find("item") != std::string::npos,
           "the register holds the inserted closing tag as keys");
    pressed(editing, "@a");
    expect(body(editing) == "a\n<li>item</li>\n<li>item</li>\n",
           "@a gives the same line as typing and adds no second closing tag");
    static_cast<void>(run_ex(editing.controller(), "set noclosetag"));
    pressed(editing, "@a");
    expect(body(editing) == "a\n<li>item</li>\n<li>item</li>\n<li>item</li>\n",
           "@a gives the same line after closetag is switched off");
    Editing off(with_close_tag(false));
    open_vim(off, html_path, "a\n");
    pressed(off, "qao<li>item<Esc>q");
    static_cast<void>(run_ex(off.controller(), "set closetag"));
    pressed(off, "@a");
    expect(body(off) == "a\n<li>item\n<li>item\n",
           "a macro recorded with closetag off adds no tag when played with it on");
}

// 打った鍵の入口だけ: `:normal!` の口（press_vim_keys）・使う人の `inoremap >`・Vim の IME の確定
// では入らない。
void verify_typed_only()
{
    Editing normal;
    open_vim(normal, html_path, "a\n");
    // Nib の Ex に `:normal` は無い。`:normal!` の意味で鍵を流す口は press_vim_keys（fixture
    // の口）。
    vim_normal(normal.controller(), "o<li>");
    expect(body(normal) == "a\n<li>\n", ":normal! types the keys without a closing tag");
    Editing mapped;
    open_vim(mapped, html_path, "\n");
    static_cast<void>(run_ex(mapped.controller(), "inoremap > >"));
    pressed(mapped, "i<div>x<Esc>");
    expect(body(mapped) == "<div>x\n", "a user's inoremap > wins over the closing tag");
    Editing ime;
    open_vim(ime, html_path, "\n");
    pressed(ime, "i<div");
    applied(ime.controller(), app::CommitText{">"});
    pressed(ime, "x<Esc>");
    expect(body(ime) == "<div>x\n", "a > confirmed by the IME in Vim INSERT adds no closing tag");
}

// 字句器を通すのは `>` か `/` の打鍵で安い断りを通った 1 回だけ。ほかの鍵・NORMAL の `>`・切った
// スイッチ・ほかの言語では 0 回（採用案 §5 の速さ）。
void verify_cost()
{
    const auto lexes = [](bool on, std::string_view path, std::string_view keys)
    {
        Editing editing(with_close_tag(on));
        open_vim(editing, path, "<div>\n");
        const std::size_t first = editing.controller().markup_place_lexes();
        pressed(editing, keys);
        return editing.controller().markup_place_lexes() - first;
    };
    expect(lexes(true, html_path, "o<p>") == 1U && lexes(true, html_path, "o<p></") == 2U,
           "a tag typed to its end reads the lexer once per > or </");
    expect(lexes(true, html_path, "oabc def = 1;<Esc>") == 0U &&
               lexes(true, html_path, ">>A x<Esc>") == 0U,
           "the other keys and NORMAL commands never read the lexer");
    expect(lexes(false, html_path, "o<p>") == 0U && lexes(true, markdown_path, "o<p>") == 0U,
           "the switch off and another language refuse before the lexer");
    expect(lexes(true, html_path, "oa b><Esc>") == 0U && lexes(true, html_path, "oa /<Esc>") == 0U,
           "a > outside an open tag and a / without < refuse before the lexer");
}

// 矩形の INSERT（`<C-v>…I` `A`）では入れない（Esc で字がほかの行へ写る・Emmet と自分のスニペットと
// 同じ断り）。
void verify_block_insert()
{
    expect(typed_in(true, html_path, "a\nb\n", "<C-v>jI<div>x<Esc>") == "<div>xa\n<div>xb\n",
           "a block insert copies <div>x to every line without a closing tag");
}

// 1 鍵の引数を待つ間の `>`（`<C-r>` のレジスタの名前）と `<C-o>` の NORMAL
// の命令（`>>`）では入らない。 INSERT の `<C-v>` は窓の貼り付けで字を待たず、REPLACE（`R`）と
// `<C-k>` の二重字は Nib に無い。
void verify_waits()
{
    expect(typed_in(true, html_path, "\n", "i<div<C-r>>x<Esc>") == "<divx\n",
           "a > given to <C-r> names a register and adds no tag");
    expect(typed_in(true, html_path, "\n", "i<div<C-o>>>x<Esc>") == "\tx<div\n",
           "the > of a NORMAL command after <C-o> adds no tag");
}

// 回数のマクロと `"A` の追記（D181 の 1・録った鍵の列をそのまま繰り返す）。
void verify_counts()
{
    Editing macro;
    open_vim(macro, html_path, "a\n");
    pressed(macro, "qao<li>item<Esc>q5@a");
    std::string lines = "a\n";
    for (int line = 0; line < 6; ++line)
    {
        lines += "<li>item</li>\n";
    }
    expect(body(macro) == lines, "5@a repeats the line with its closing tag five times");
    Editing append;
    open_vim(append, html_path, "a\n");
    pressed(append, "qao<li><Esc>qqAo<p><Esc>q@a");
    expect(body(append) == "a\n<li></li>\n<p></p>\n<li></li>\n<p></p>\n",
           "a recording appended with qA keeps both closing tags");
    // 回数つきの INSERT と `.` は入れ子や崩れた形になる。案 A（鍵の列で録る・D181）の帰結で、本物の
    // Vim 9.1 に同じ鍵の列を流した結果と同じ（probe:
    // D:/NeNeNib/temp/2429/vim/probe.vim）。限界として 受け（採用案 §9）、形は hide の試用で聞く。
    expect(typed_in(true, html_path, "\n", "3i<li><Esc>") == "<li><li><li></li></li></li>\n",
           "3i nests the closing tags as Vim does with the same keys");
    Editing dot;
    open_vim(dot, html_path, "a\n");
    pressed(dot, "o<li><Esc>3.");
    expect(body(dot) == "a\n<li></li>\n<li>\n<li>\n<li></li></li></li>\n",
           "3. after o<li> splits the lines as Vim does with the same keys");
}

// `i<div><Esc>` の後に `u` を戻し切ったら未保存の印が消える（`<C-g>u` が空の単位を残さない）。
void verify_saved_mark()
{
    Editing editing;
    open_vim(editing, html_path, "\n");
    pressed(editing, "i<div><Esc>");
    const bool modified =
        editing.controller().frame().document.save_state == core::SaveState::modified;
    pressed(editing, "uu");
    expect(modified && body(editing) == "\n" &&
               editing.controller().frame().document.save_state == core::SaveState::saved,
           "undoing everything typed clears the unsaved mark");
}

// 穴埋めの場所の中の `>`: 閉じタグは場所の中の編集で、穴埋めは続く（採用案 §4.2）。
void verify_snippet()
{
    Editing editing;
    open_vim(editing, html_path, "\n");
    pressed(editing, "i");
    editing.controller().insert_snippet(core::OffsetRange{core::Offset{0}, core::Offset{0}},
                                        "${1:a} ${2:b}");
    pressed(editing, "<i>");
    expect(editing.controller().snippet_active() && body(editing) == "<i></i> b\n",
           "a closing tag inside a field keeps the snippet going in Vim INSERT");
    pressed(editing, "x<Tab>y<Esc>");
    expect(body(editing) == "<i>x</i> y\n", "Tab goes on to the next field after the closing tag");
}

constexpr std::string_view slash_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["<","/",">"]}}}})";

[[nodiscard]] SettingsReading served_settings()
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"html", std::string{R"("C:\tools\html-ls.exe" --stdio)"}}};
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

// 順（採用案 §4.2 の Vim の表）: 閉じタグ → 言語サーバー。`</` を補った打鍵の `/` は面を頼まない。
void verify_language_server()
{
    const auto asked = [](std::string_view keys)
    {
        Editing editing(served_settings());
        open_vim(editing, html_path, "<ul>\n");
        editing.language_server().serve(app::ServerStarted{});
        static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
        editing.language_server().serve(app::ServerMessage{std::string{slash_answer}});
        static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
        pressed(editing, keys);
        const std::size_t first =
            editing.language_server().requests("textDocument/completion").size();
        pressed(editing, "/");
        return std::pair{editing.language_server().requests("textDocument/completion").size() -
                             first,
                         body(editing)};
    };
    expect(asked("A<") == std::pair{std::size_t{0}, std::string{"<ul></ul>\n"}},
           "a / that fills the name asks no completion in Vim INSERT");
    expect(asked("Aa").first == 1U, "a / that fills nothing asks as before");
}

constexpr std::string_view open_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["<"]}}}})";

// 自動の面が開いたままで `>` を打つ: 閉じタグを流した後、面は古い位置に残らない。
void verify_open_face()
{
    Editing editing(served_settings());
    open_vim(editing, html_path, "\n");
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{open_answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    pressed(editing, "i<");
    auto &server = editing.language_server();
    server.answer(server.requests("textDocument/completion").back(),
                  R"([{"label":"div"},{"label":"dialog"}])");
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    pressed(editing, "d");
    const bool shown = editing.controller().frame().completion.has_value();
    pressed(editing, "iv>");
    const auto &face = editing.controller().frame().completion;
    expect(shown && !face.has_value() && body(editing) == "<div></div>\n",
           "the face opened by < closes when > adds the closing tag");
}
} // namespace

void verify_closing_tag_vim()
{
    verify_keys();
    verify_rows();
    verify_undo();
    verify_dot();
    verify_last_insert();
    verify_macro();
    verify_typed_only();
    verify_cost();
    verify_language_server();
    verify_block_insert();
    verify_waits();
    verify_counts();
    verify_saved_mark();
    verify_snippet();
    verify_open_face();
}
} // namespace nenenib::tests
