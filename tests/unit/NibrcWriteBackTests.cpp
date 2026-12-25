// #2200 の段 4: 設定の面・`:set`・`:map` で変えた値を `.nibrc` の行にも書く道（ADR 0206 の決定 8・9
// と 段 4 の追補・D173・D175 の (1)）。ファイルには触れない（替え玉の口 ScriptedNibrc）。--nibrc が
// 続けて回す。
#include "ChangeSetting.hpp"
#include "CloseSettings.hpp"
#include "Editing.hpp"
#include "EndSession.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "FocusSettingsRow.hpp"
#include "InsertText.hpp"
#include "OpenDocument.hpp"
#include "OpenNibrcLine.hpp"
#include "OpenSettings.hpp"
#include "ReadNibrc.hpp"
#include "Scopes.hpp"
#include "SessionEnd.hpp"
#include "SettingsFailure.hpp"
#include "SettingsRowView.hpp"
#include "SettingsRows.hpp"
#include "SettingsView.hpp"
#include "TestSupport.hpp"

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
    const std::size_t reads = editing.nibrc().reads();
    typed(editing, "set scrolloff=8");
    expect(editing.nibrc().reads() == reads, "it is reported once");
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
    applied(editing.controller(), app::OpenNibrcLine{3});
    const auto caret = editing.controller().frame().caret.position;
    expect(!editing.controller().settings_open() && caret.line.value == 3 &&
               caret.column.value == 1 && editing.controller().text().text().starts_with("\" top"),
           "pressing the badge closes the panel and lands on the line");
    Editing plain;
    applied(plain.controller(), app::ReadNibrc{});
    applied(plain.controller(), app::OpenSettings{});
    expect(plain.nibrc().reads() == 1, "without a .nibrc the panel reads nothing");
}
} // namespace

void verify_nibrc_write_back_contracts()
{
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
