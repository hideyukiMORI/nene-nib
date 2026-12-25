// #2200 の段 4: 設定の面・`:set`・`:map` で変えた値を `.nibrc` の行にも書く道（ADR 0206 の決定 8・9
// と 段 4 の追補・D173・D175 の (1)）。ファイルには触れない（替え玉の口 ScriptedNibrc）。--nibrc が
// 続けて回す。
#include "AnswerVimKeys.hpp"
#include "ChangeSetting.hpp"
#include "CloseSettings.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "EndSession.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FocusSettingsRow.hpp"
#include "InsertText.hpp"
#include "NibrcFailure.hpp"
#include "OpenDocument.hpp"
#include "OpenNibrcLine.hpp"
#include "OpenSettings.hpp"
#include "ReadNibrc.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "SessionEnd.hpp"
#include "SettingsFailure.hpp"
#include "SettingsRowView.hpp"
#include "SettingsRows.hpp"
#include "SettingsView.hpp"
#include "TestSupport.hpp"
#include "VimKeysChoice.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view direct_path = "C:\\Users\\nib\\.nibrc";

// bytes の `.nibrc` を起動で読んだ窓。
void started(Editing &editing, std::string_view bytes)
{
    editing.nibrc().place(true, false);
    editing.nibrc().serve(std::string(bytes));
    applied(editing.controller(), app::ReadNibrc{});
}

[[nodiscard]] std::string message_of(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

void typed(Editing &editing, std::string_view command)
{
    static_cast<void>(run_ex(editing.controller(), std::string(command)));
}

// 設定の口に最後に書いた割り当ての行の数。
[[nodiscard]] std::size_t written_maps(Editing &editing)
{
    const auto &written = editing.settings().written();
    return written.has_value() ? written.value().maps.size() : 0;
}

// `:set` は行の値だけを書き、コメントとほかの行はバイトのまま。設定のファイルも今までどおり書く。
void verify_set_rewrites()
{
    Editing editing;
    started(editing, "\" mine\r\nset so=3 ic\r\ncolorscheme desert\r\n");
    typed(editing, "set scrolloff=9");
    expect(editing.nibrc().bytes() == "\" mine\r\nset so=9 ic\r\ncolorscheme desert\r\n" &&
               editing.settings().writes() == 1 && editing.nibrc().rewrites() == 1,
           ":set writes the value back to its line in .nibrc");
    typed(editing, "set scrolloff=9");
    expect(editing.nibrc().rewrites() == 1 && editing.settings().writes() == 1,
           "the same value writes nothing");
    typed(editing, "set shiftwidth=2");
    expect(editing.nibrc().rewrites() == 1 && editing.settings().writes() == 2,
           "a value without a line is not added");
    typed(editing, "colorscheme morning");
    expect(editing.nibrc().bytes().find("colorscheme morning") != std::string::npos,
           ":colorscheme writes its name back");
}

// `.nibrc` が無い・読んでいない窓では、口を 1 度も呼ばない（速さも振る舞いも今まで）。
void verify_absent()
{
    Editing editing;
    applied(editing.controller(), app::ReadNibrc{});
    typed(editing, "set scrolloff=9");
    typed(editing, "nmap jj x");
    typed(editing, "nunmap jj");
    applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(editing.nibrc().reads() == 1 && editing.nibrc().rewrites() == 0 &&
               editing.settings().writes() == 3,
           "without a .nibrc nothing but the start touches its place");
}

// 書く直前に読んだ中身に当てる: 起動の後に外で足した行を消さず、置く間の変更にも当て直す。
void verify_current_bytes()
{
    Editing editing;
    started(editing, "set so=3\n");
    editing.nibrc().serve("set ic\nset so=3\n");
    typed(editing, "set scrolloff=9");
    expect(editing.nibrc().bytes() == "set ic\nset so=9\n",
           "the rewrite starts from the bytes read just before it");
    editing.nibrc().change_outside("\" later\nset so=9\n");
    typed(editing, "set scrolloff=4");
    expect(editing.nibrc().bytes() == "\" later\nset so=4\n" &&
               message_of(editing).find('4') != std::string::npos,
           "a change made while writing is read again and kept");
}

// 設定の面は閉じるときに 1 回だけ書き、行も同じ 1 回で直る。
void verify_panel()
{
    Editing editing;
    started(editing, "set nowrap\n");
    const auto row =
        std::ranges::find_if(core::settings_rows, [](const core::SettingsRow &entry)
                             { return core::settings_row_set_name(entry.subject) == "wrap"; });
    applied(editing.controller(), app::OpenSettings{});
    applied(editing.controller(),
            app::FocusSettingsRow{static_cast<std::size_t>(row - core::settings_rows.begin())});
    applied(editing.controller(), app::ChangeSetting{true});
    expect(editing.nibrc().rewrites() == 0, "an open panel writes nothing yet");
    applied(editing.controller(), app::CloseSettings{});
    expect(editing.nibrc().bytes() == "set wrap\n" && editing.nibrc().rewrites() == 1 &&
               editing.settings().writes() == 1,
           "closing the panel writes the changed line once");
}

// 書けなければ設定だけ書いて 1 行知らせ、窓を閉じるときにもう 1 回だけ試す。
void verify_retry()
{
    Editing editing;
    started(editing, "set ic\nset so=3\n");
    editing.nibrc().hold(true);
    typed(editing, "set scrolloff=9");
    expect(editing.settings().writes() == 1 && editing.nibrc().bytes() == "set ic\nset so=3\n" &&
               message_of(editing).find("2 行目") != std::string::npos,
           "a .nibrc that cannot be written names the line and the settings are still saved");
    editing.nibrc().hold(false);
    applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(editing.nibrc().bytes() == "set ic\nset so=9\n" && editing.nibrc().rewrites() == 2 &&
               editing.settings().writes() == 1,
           "closing the window tries the line once more");
    Editing unsaved;
    started(unsaved, "set so=3\n");
    unsaved.settings().fail(app::SettingsFailure::unwritable);
    typed(unsaved, "set scrolloff=9");
    expect(unsaved.nibrc().rewrites() == 0, "a refused :set leaves .nibrc alone too");
}

// 消えた `.nibrc` は作り直さず 1 回だけ知らせる。書き方の無い値（Windows
// に合わせる配色）も知らせる。
void verify_unwritten()
{
    Editing editing;
    started(editing, "set so=3\n");
    editing.nibrc().vanish();
    typed(editing, "set scrolloff=9");
    expect(editing.nibrc().rewrites() == 0 &&
               message_of(editing).find(".nibrc") != std::string::npos,
           "a .nibrc that went away is reported and not made again");
    typed(editing, "set scrolloff=8");
    expect(message_of(editing).find(".nibrc") == std::string::npos &&
               editing.nibrc().rewrites() == 0,
           "it is reported once");
    // 戻ったら数え直す（#2487 の再レビュー L4）。
    editing.nibrc().serve("set so=8\n");
    typed(editing, "set expandtab");
    editing.nibrc().vanish();
    typed(editing, "set scrolloff=7");
    expect(message_of(editing).find(".nibrc") != std::string::npos,
           "review L4: a file that went away again is reported again");
}

// `:map` は同じ左辺とモードの行の右辺を書き直し、行が決めている割り当ての `:unmap` は断る。
void verify_maps()
{
    Editing editing;
    started(editing, "nmap jj x\nlet mapleader = \",\"\n");
    typed(editing, "nnoremap jj dd");
    expect(editing.nibrc().bytes().starts_with("nnoremap jj dd\n"),
           ":map writes the right side back to its line");
    typed(editing, "nunmap jj");
    expect(message_of(editing).find("1 行目") != std::string::npos &&
               editing.settings().writes() == 1 && written_maps(editing) == 1,
           ":unmap of a mapping set in .nibrc is refused with its line");
    typed(editing, "nmap kk x");
    typed(editing, "nunmap kk");
    expect(written_maps(editing) == 1 && editing.settings().writes() == 3,
           ":unmap of another mapping works as before");
    typed(editing, "let mapleader = \"\\<Space>\"");
    expect(editing.nibrc().bytes() == "nnoremap jj dd\nlet mapleader = \"\\<Space>\"\n",
           "mapleader is written back as a Vim string");
}

// `.nibrc` を開いているタブは外の変更の道で確かめ直す。未保存の本文には触れない。
void verify_open_tab()
{
    Editing editing;
    editing.files().hold_at(std::string(direct_path), Bytes{"set so=3\n"});
    editing.reads().stamp_at(std::string(direct_path), app::FileStamp{9, 1});
    started(editing, "set so=3\n");
    applied(editing.controller(),
            app::OpenDocument{core::FilePath::parse(std::string(direct_path)).value()});
    applied(editing.controller(), app::InsertText{"\" "});
    const std::size_t before = editing.stamps().checks();
    typed(editing, "set scrolloff=9");
    expect(editing.stamps().checks() == before + 1 &&
               editing.controller().text().text() == "\" set so=3\n" &&
               editing.nibrc().bytes() == "set so=9\n",
           "a .nibrc tab with unsaved changes keeps its text and is checked against the disk");
    typed(editing, "set shiftwidth=2");
    expect(editing.stamps().checks() == before + 1, "nothing written asks for no check");
}

// 設定の面の札（D176 の (3)）: 値を決めている行の番号・無い行は 0・押すと面を閉じてその行を開く。
// 読むのは面を開いた 1 回だけで、`.nibrc` の無い窓では読まない。
void verify_badges()
{
    Editing editing;
    editing.files().hold_at(std::string(direct_path),
                            Bytes{"\" top\nset nowrap\nset wrap gfn=Consolas:h12\nset sw=x\n"});
    started(editing, "\" top\nset nowrap\nset wrap gfn=Consolas:h12\nset sw=x\n");
    const std::size_t reads = editing.nibrc().reads();
    applied(editing.controller(), app::OpenSettings{});
    const auto line_of = [&editing](std::string_view name) -> std::size_t
    {
        const auto view = editing.controller().settings_view();
        const auto row =
            std::ranges::find(view.value().rows, name, &app::SettingsRowView::set_name);
        return row == view.value().rows.end() ? 99 : row->nibrc_line;
    };
    expect(line_of("wrap") == 3 && line_of("guifont") == 3 && line_of("fontsize") == 3 &&
               line_of("shiftwidth") == 0 && line_of("colorscheme") == 0 &&
               editing.nibrc().reads() == reads + 1,
           "a settings row names the last good line of .nibrc that sets it");
    applied(editing.controller(), app::OpenNibrcLine{core::EditorFeature::wrap});
    const auto caret = editing.controller().frame().caret.position;
    expect(!editing.controller().settings_open() && caret.line.value == 3 &&
               caret.column.value == 1 && editing.controller().text().text().starts_with("\" top"),
           "pressing the badge closes the panel and lands on the line");
    Editing plain;
    applied(plain.controller(), app::ReadNibrc{});
    applied(plain.controller(), app::OpenSettings{});
    expect(plain.nibrc().reads() == 1, "without a .nibrc the panel reads nothing");
}

[[nodiscard]] core::EditorSettings written_settings(Editing &editing)
{
    return editing.settings().written().value_or(core::default_editor_settings());
}

// 開いている設定の面の、`:set` の名前 name の行の札の番号（無ければ 0）。
[[nodiscard]] std::size_t badge_line(Editing &editing, std::string_view name)
{
    const auto view = editing.controller().settings_view();
    if (!view.has_value())
    {
        return 0;
    }
    const auto &rows = view.value().rows;
    const auto row = std::ranges::find(rows, name, &app::SettingsRowView::set_name);
    return row == rows.end() ? 0 : row->nibrc_line;
}

[[nodiscard]] bool told_unwritten(Editing &editing)
{
    return message_of(editing).find("書き直せませんでした") != std::string::npos;
}

// 書けなかった値の当て直し（#2487 のレビュー M1・D173 の「後から変えた方が勝つ」）: 行の値が書けな
// かったときのままなら当て、外で変わっていたら捨てる。行が動いただけ・綴りが違うだけなら当てる。
void verify_retry_yields()
{
    const auto closed =
        [](std::string_view before, std::string_view command, std::string_view outside)
    {
        Editing editing;
        started(editing, before);
        editing.nibrc().hold(true);
        typed(editing, command);
        editing.nibrc().hold(false);
        editing.nibrc().serve(std::string(outside));
        applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
        return editing.nibrc().bytes();
    };
    expect(closed("set so=3\n", "set scrolloff=9", "set so=7\n") == "set so=7\n",
           "review M1: a line edited after the failed write is not overwritten");
    expect(closed("set so=3\n", "set scrolloff=9", "\" a\n\nset ic scrolloff=3\n") ==
               "\" a\n\nset ic scrolloff=9\n",
           "review M1: the same value on another line is still written");
    expect(closed("set so=3\n", "set scrolloff=9", "\" gone\n") == "\" gone\n",
           "review M1: a line removed outside is not added");
    expect(closed("nmap jj x\n", "nmap jj dd", "nmap jj p\n") == "nmap jj p\n" &&
               closed("nmap jj x\n", "nmap jj dd", "\" a\nnmap jj x\n") == "\" a\nnmap jj dd\n",
           "review M1: a mapping follows the same rule");
    // 1 つは外で変わり、1 つはそのまま: そのままの方だけを当てる。書けない間に外で変わっても同じ。
    Editing editing;
    started(editing, "set so=3 sw=2\n");
    editing.nibrc().hold(true);
    typed(editing, "set scrolloff=9");
    typed(editing, "set shiftwidth=4");
    editing.nibrc().serve("set so=7 sw=2\n");
    typed(editing, "set expandtab");
    editing.nibrc().hold(false);
    typed(editing, "set noexpandtab");
    expect(editing.nibrc().bytes() == "set so=7 sw=4\n",
           "review M1: only the value changed outside gives up its retry");
    typed(editing, "set scrolloff=5");
    expect(editing.nibrc().bytes() == "set so=5 sw=4\n",
           "review M1: a value set again later is written");
}

// 同じ残りの知らせは 1 回（レビュー M2）。関係の無い変更の答えを隠さず、再試行は続ける。
void verify_told_once()
{
    Editing editing;
    started(editing, "set so=3 sw=2\n");
    editing.nibrc().hold(true);
    typed(editing, "set scrolloff=9");
    expect(told_unwritten(editing), "review M2: the first miss is reported");
    const std::size_t tried = editing.nibrc().rewrites();
    typed(editing, "set expandtab");
    expect(!told_unwritten(editing) && !message_of(editing).empty() &&
               editing.nibrc().rewrites() == tried + 1,
           "review M2: an unrelated change keeps its answer and still tries again");
    typed(editing, "set shiftwidth=4");
    expect(told_unwritten(editing), "review M2: another value that cannot be written is reported");
    Editing unreadable;
    started(unreadable, "set so=3\n");
    unreadable.nibrc().refuse(app::NibrcFailure::unreadable);
    typed(unreadable, "set shiftwidth=4");
    expect(message_of(unreadable).find(".nibrc") == std::string::npos,
           "review M2: a value without a line is not reported while the file is unreadable");
    typed(unreadable, "set scrolloff=9");
    expect(message_of(unreadable).find(".nibrc") != std::string::npos,
           "review M2: a value with a line is reported when the file is unreadable");
    typed(unreadable, "set expandtab");
    expect(message_of(unreadable).find(".nibrc") == std::string::npos,
           "review M2: the unreadable file is reported once");
    unreadable.nibrc().serve("set so=3\n");
    typed(unreadable, "set noexpandtab");
    expect(unreadable.nibrc().bytes() == "set so=9\n", "review M2: the retry goes on");
}

// 一瞬消えて戻った `.nibrc`（レビュー L1）: 書き直し・札・`:unmap`
// の断りが戻る。中身の値は効かせない。
void verify_comes_back()
{
    Editing editing;
    started(editing, "set so=3\nnmap jj x\n");
    editing.nibrc().vanish();
    typed(editing, "set scrolloff=9");
    editing.nibrc().serve("set so=6 sw=2\nnmap jj x\n");
    typed(editing, "set expandtab");
    expect(editing.nibrc().bytes() == "set so=6 sw=2\nnmap jj x\n" &&
               written_settings(editing).scrolloff == 9 &&
               written_settings(editing).indent.shift_width == 8,
           "review L1: the values of a file that came back are not adopted");
    typed(editing, "nunmap jj");
    expect(message_of(editing).find("2 行目") != std::string::npos,
           "review L1: :unmap is refused again");
    typed(editing, "set scrolloff=8");
    expect(editing.nibrc().bytes() == "set so=8 sw=2\nnmap jj x\n",
           "review L1: the lines are written again without a restart");
    applied(editing.controller(), app::OpenSettings{});
    expect(badge_line(editing, "shiftwidth") == 1, "review L1: the badges come back");
}

// `guifont=名前:h大きさ` は 2 つの値。Nib で変えた方だけを替え、もう片方は外で直した今の値を残す
// （#2487 の再レビュー M3・D173）。当て直しも片方ずつ。
void verify_font_parts()
{
    Editing editing;
    started(editing, "set gfn=Consolas:h12\n");
    editing.nibrc().serve("set gfn=Cascadia Mono:h12\n");
    typed(editing, "set fontsize=12.5");
    expect(editing.nibrc().bytes() == "set gfn=Cascadia Mono:h12.5\n",
           "review M3: changing the size keeps the family edited outside");
    editing.nibrc().serve("set gfn=Cascadia Mono:h20\n");
    typed(editing, "set guifont=Cascadia Code:h12.5");
    expect(editing.nibrc().bytes() == "set gfn=Cascadia Code:h20\n",
           "review M3: changing the family keeps the size edited outside");
    editing.nibrc().serve("set gfn:Cascadia Mono:h20\n");
    typed(editing, "set fontsize=13");
    expect(editing.nibrc().bytes() == "set gfn:Cascadia Mono:h13\n",
           "review L5: the colon form keeps the family edited outside too");
    editing.nibrc().serve("set gfn=Consolas:h20\n");
    editing.nibrc().hold(true);
    typed(editing, "set fontsize=14");
    editing.nibrc().hold(false);
    typed(editing, "set expandtab");
    expect(editing.nibrc().bytes() == "set gfn=Consolas:h14\n",
           "review M3: the retry writes only the size");
}

// 札で開くタブに未保存の行の足し引きがあれば、その本文の同じ設定の行へ着地する（レビュー L3）。
void verify_badge_in_edited_tab()
{
    const auto landed = [](std::string_view typed_text, bool all)
    {
        Editing editing;
        editing.files().hold_at(std::string(direct_path), Bytes{"\" top\nset nowrap\n"});
        started(editing, "\" top\nset nowrap\n");
        applied(editing.controller(),
                app::OpenDocument{core::FilePath::parse(std::string(direct_path)).value()});
        if (all)
        {
            applied(editing.controller(), app::SelectAll{});
        }
        applied(editing.controller(), app::InsertText{std::string(typed_text)});
        applied(editing.controller(), app::OpenSettings{});
        applied(editing.controller(), app::OpenNibrcLine{core::EditorFeature::wrap});
        return editing.controller().frame().caret.position.line.value;
    };
    expect(landed("\" new\n\n", false) == 4,
           "review L3: the badge follows the line in an edited tab");
    expect(landed("set wrap\n\n\n", true) == 1 && landed("\" a\n\n\n", true) == 2,
           "review L3: another line that sets it, or the line of the file");
}
// `:setlocal` の字下げの 4 つは今の文書だけの値なので、設定のファイルにも `.nibrc` の行にも書かない
// （#2463 との合流・ADR 0206 の段 4 の追補）。置いた後にほかの値や既定を書いても、文書の値は行に
// 混ざらない。
void verify_setlocal_stays_in_the_document()
{
    constexpr std::string_view lines = "set ts=4 sw=4 noet sts=4\nset so=3\n";
    Editing editing;
    started(editing, lines);
    const auto width = [&editing] { return editing.controller().text().tab_stop().columns(); };
    expect(width() == 4, "a tabstop line in .nibrc takes effect");
    const std::size_t reads = editing.nibrc().reads();
    typed(editing, "setlocal ts=2 sw=2 et sts=2");
    expect(width() == 2 && editing.nibrc().bytes() == lines && editing.nibrc().rewrites() == 0 &&
               editing.nibrc().reads() == reads && editing.settings().writes() == 0,
           ":setlocal writes neither the settings nor .nibrc");
    typed(editing, "set scrolloff=9");
    expect(width() == 2 && editing.nibrc().bytes() == "set ts=4 sw=4 noet sts=4\nset so=9\n" &&
               written_settings(editing).indent.tab_stop.columns() == 4,
           "writing another value leaves the values of the document out");
    typed(editing, "setglobal ts=6");
    expect(width() == 2 && editing.nibrc().bytes().starts_with("set ts=6 sw=4 noet sts=4\n"),
           ":setglobal writes the default and keeps the document");
    applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(editing.nibrc().bytes().starts_with("set ts=6 sw=4 noet sts=4\n"),
           "closing the window writes no value of the document");
}

// `tabstop` / `ts` は `.nibrc` の許す表・書き直し・札の対象（#2463 との合流）。
void verify_tab_stop_line()
{
    Editing editing;
    started(editing, "set tabstop=2\nsetlocal ts:4\n");
    applied(editing.controller(), app::OpenSettings{});
    expect(badge_line(editing, "tabstop") == 2, "the Tab width row names the line that sets it");
    applied(editing.controller(), app::CloseSettings{});
    typed(editing, "setlocal ts=2");
    typed(editing, "set ts=8");
    expect(editing.nibrc().bytes() == "set tabstop=2\nsetlocal ts:8\n" &&
               written_settings(editing).indent.tab_stop.columns() == 8 &&
               editing.controller().text().tab_stop().columns() == 8,
           ":set ts= writes the settings and the line and releases the document");
}
// 重なる鍵の答え `vim_keys`（ADR 0210）は `.nibrc` にも `:set` にも名前を持たない（D158 / D186）。
// 答えは settings.v9 だけに書き、そのとき文書の `:setlocal` の値はどちらにも混ざらない（#2463・
// #2476 との合流）。
void verify_vim_keys_answer()
{
    constexpr std::string_view lines = "set ts=4\nset so=3\n";
    Editing editing;
    started(editing, lines);
    typed(editing, "setlocal ts=2");
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    expect(editing.controller().vim_keys_question_open(), "the first Vim mode asks");
    applied(editing.controller(), app::AnswerVimKeys{core::VimKeysChoice::windows});
    const auto saved = written_settings(editing);
    expect(saved.vim_keys == core::VimKeysChoice::windows && saved.indent.tab_stop.columns() == 4 &&
               editing.settings().writes() == 1 && editing.nibrc().bytes() == lines &&
               editing.nibrc().rewrites() == 0,
           "the answer is written to the settings and not to .nibrc");
    typed(editing, "set vim_keys=vim");
    expect(written_settings(editing).vim_keys == core::VimKeysChoice::windows &&
               editing.settings().writes() == 1,
           ":set has no name for the answer");

    Editing named;
    started(named, "set vim_keys=windows\n");
    expect(message_of(named).find("vim_keys") != std::string::npos,
           "a vim_keys line in .nibrc is told as a mistake");
    applied(named.controller(), app::SelectEditMode{core::EditMode::vim});
    expect(named.controller().vim_keys_question_open(),
           "a vim_keys line in .nibrc answers nothing");
}
} // namespace

void verify_nibrc_write_back_contracts()
{
    verify_vim_keys_answer();
    verify_setlocal_stays_in_the_document();
    verify_tab_stop_line();
    verify_retry_yields();
    verify_told_once();
    verify_comes_back();
    verify_badge_in_edited_tab();
    verify_font_parts();
    verify_badges();
    verify_set_rewrites();
    verify_absent();
    verify_current_bytes();
    verify_panel();
    verify_retry();
    verify_unwritten();
    verify_maps();
    verify_open_tab();
}
} // namespace nenenib::tests
