// #2472: `.nibrc` の段 3b（#2200 の段 3 の後半・ADR 0206 の 2026-12-25 の追補）。Nib の中の保存の
// 検査と断り・保存で効かせて settings.vN を揃える・閉じる確認が読む問い。ファイルには触れない
// （替え玉の口 ScriptedNibrc と ScriptedFiles）。--nibrc が続けて回す。
#include "AutosaveFailure.hpp"
#include "AutosaveId.hpp"
#include "AutosaveTick.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorSettings.hpp"
#include "EndSession.hpp"
#include "ExWindowState.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "InsertText.hpp"
#include "NewTab.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
#include "OpenCustomization.hpp"
#include "OpenDocument.hpp"
#include "ReadNibrc.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "SaveGuard.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "SessionEnd.hpp"
#include "SettingsFailure.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

constexpr std::string_view direct_path = "C:\\Users\\nib\\.nibrc";
constexpr std::string_view nested_path = "C:\\Users\\nib\\.config\\nib\\nibrc";
constexpr std::string_view plain_path = "C:\\work\\plain.txt";
// 2 行目の 5 バイト目からが誤り（`cursorlin`）。
constexpr std::string_view broken = "set scrolloff=3\r\nset cursorlin\r\n";

[[nodiscard]] core::FilePath path_at(std::string_view path)
{
    return core::FilePath::parse(std::string(path)).value();
}

[[nodiscard]] app::SaveDocument saving(std::string_view path,
                                       core::TextEncoding encoding = core::TextEncoding::utf8)
{
    return app::SaveDocument{path_at(path), encoding};
}

// path のファイルを開き、先頭に空行を 1 つ打って未保存にする。
void open_edited(Editing &editing, std::string_view path, std::string_view body)
{
    editing.files().hold_at(std::string(path), Bytes{std::string(body)});
    applied(editing.controller(), app::OpenDocument{path_at(path)});
    applied(editing.controller(), app::InsertText{"\n"});
}

[[nodiscard]] std::string message_of(Editing &editing)
{
    const auto &message = editing.controller().frame().command_message;
    return message.has_value() ? std::string(message.value().text()) : std::string{};
}

[[nodiscard]] core::SaveState state_of(Editing &editing)
{
    return editing.controller().delivery().document.save_state;
}

[[nodiscard]] std::size_t caret_line(Editing &editing)
{
    return editing.controller().frame().caret.position.line.value;
}

// 設定の口に最後に書いた値の scrolloff（書いていなければ値なし）。
[[nodiscard]] std::optional<std::size_t> written_scrolloff(Editing &editing)
{
    const auto &written = editing.settings().written();
    return written.has_value() ? std::optional{written.value().scrolloff} : std::nullopt;
}

[[nodiscard]] std::string refused_text(std::string_view body, core::DisplayLanguage language)
{
    return core::nibrc_refused_text(
               core::nibrc_overlay(body, core::default_editor_settings(), core::ExWindowState{}),
               language)
        .value_or("");
}

// 断りの 1 行: 誤りが無ければ無い（警告は断らない）・数と行の番号と最初の誤りの文・4 つ以上は `…`・
// ファイル全体の問題は行の番号の無い文。
void verify_refused_text()
{
    using enum core::DisplayLanguage;
    expect(refused_text("set scrolloff=3\nset scrolloff=4\n", japanese).empty() &&
               refused_text("", japanese).empty(),
           "warnings and an empty file do not refuse a save");
    expect(refused_text(broken, japanese) ==
               "`.nibrc` に誤りが 1 つあるので保存しませんでした（2 行目）: `cursorlin` "
               "という設定はありません。`cursorline` ですか",
           "the refusal names the count, the line, the reason and the close name");
    const std::string many = refused_text("syntax on\nset wrap\nw\nq\nw\n", english);
    expect(many.find("4 error(s) on line 1, 3, 4, …") != std::string::npos,
           "the refusal lists the first three lines");
    const core::NibrcOverlay large{
        core::default_editor_settings(), core::ExWindowState{}, {core::nibrc_too_large_issue()}};
    const auto whole = core::nibrc_refused_text(large, simplified_chinese);
    expect(whole.has_value() && whole.value().find("64") != std::string::npos &&
               whole.value().find("行") == std::string::npos,
           "a problem of the whole file names no line");
    const core::NibrcOverlay counted{
        core::default_editor_settings(), core::ExWindowState{}, {}, 2, 2};
    expect(core::nibrc_refused_text(counted, english) ==
               std::optional{std::string("`.nibrc` was not saved: 2 error(s).")},
           "errors that were only counted still refuse the save");
}

// Ctrl+S（と閉じる確認の「保存する」・名前を付けて保存）: 書かず、設定も変えず、未保存のまま、
// 最初の誤りへキャレットを置いて知らせ、診断を今の本文に合わせる。
void verify_save_refused()
{
    Editing editing;
    editing.nibrc().place(true, false);
    open_edited(editing, direct_path, broken);
    const std::size_t rung = editing.bell().rings();
    expect(editing.controller().nibrc_save_refused(), "the closing question sees the errors");
    applied(editing.controller(), saving(direct_path));
    const auto frame = editing.controller().frame();
    expect(editing.files().writes() == 0 && editing.settings().writes() == 0 &&
               editing.nibrc().reads() == 0 && state_of(editing) == core::SaveState::modified,
           "saving a .nibrc with an error writes neither file and keeps the changes");
    expect(caret_line(editing) == 3 && frame.caret.position.column.value == 5 &&
               message_of(editing).find("cursorline") != std::string::npos &&
               message_of(editing).find('3') != std::string::npos &&
               frame.diagnostic_counts.errors == 1 && editing.bell().rings() == rung + 1,
           "the refusal puts the caret on the first error and says the line, reason and hint");
}

// 警告だけ・誤り無しは書けて、起動と同じ道で効き、settings.vN に効いている値が書かれる。
void verify_save_applied()
{
    Editing editing;
    editing.nibrc().place(true, false);
    open_edited(editing, direct_path, "set scrolloff=3\r\nset scrolloff=4\r\nset nohlsearch\r\n");
    expect(!editing.controller().nibrc_save_refused(), "warnings leave the usual question");
    editing.nibrc().serve("set scrolloff=4\r\nset nohlsearch\r\n");
    applied(editing.controller(), saving(direct_path));
    expect(editing.files().writes() == 1 && state_of(editing) == core::SaveState::saved &&
               editing.nibrc().reads() == 1 && editing.settings().writes() == 1 &&
               written_scrolloff(editing) == std::optional{std::size_t{4}},
           "a .nibrc without errors is saved, takes effect and is written to the settings file");
    // 起動で重ねた値は書かれていないので、値が今と同じでも保存で揃える。
    applied(editing.controller(), app::InsertText{"\n"});
    applied(editing.controller(), saving(direct_path));
    expect(editing.settings().writes() == 2, "each save lines the settings file up (D167)");
}

// 設定を書けなければ値は効いたまま、窓を閉じるときにもう 1 回だけ書く。
void verify_settings_retry()
{
    Editing editing;
    editing.nibrc().place(true, false);
    open_edited(editing, direct_path, "set scrolloff=4\r\n");
    editing.nibrc().serve("set scrolloff=4\r\n");
    editing.settings().fail(app::SettingsFailure::unwritable);
    const auto delivered = editing.controller().apply(saving(direct_path));
    expect(delivered.settings_failure.has_value() && state_of(editing) == core::SaveState::saved,
           "a settings file that cannot be written is reported and the .nibrc stays saved");
    editing.settings().fail(std::nullopt);
    applied(editing.controller(), app::EndSession{app::SessionEnd::window_closed});
    expect(editing.settings().writes() == 2 &&
               written_scrolloff(editing) == std::optional{std::size_t{4}},
           "closing the window tries the settings file once more");
}

// 断るのは効く 1 枚だけ: 直下が在る間の入れ子・ほかのファイル・`.nibrc` を別の名前へ、は断らない。
void verify_only_in_effect()
{
    Editing shadowed;
    shadowed.nibrc().place(true, true);
    open_edited(shadowed, nested_path, broken);
    shadowed.nibrc().serve("set scrolloff=4\r\n");
    applied(shadowed.controller(), saving(nested_path));
    expect(shadowed.files().writes() == 1 && shadowed.settings().writes() == 0,
           "a .nibrc that is not in effect is saved unchecked and changes nothing");
    Editing nested;
    nested.nibrc().place(false, true);
    open_edited(nested, nested_path, broken);
    applied(nested.controller(), saving(nested_path));
    expect(nested.files().writes() == 0, "the nested file is checked when it is the one in effect");
    Editing plain;
    plain.nibrc().place(true, false);
    open_edited(plain, plain_path, broken);
    applied(plain.controller(), saving(plain_path));
    expect(plain.files().writes() == 1 && plain.nibrc().reads() == 0 &&
               plain.nibrc().finds() == 0 && plain.settings().writes() == 0,
           "saving another file never touches the .nibrc places");
    Editing copied;
    copied.nibrc().place(true, false);
    open_edited(copied, direct_path, broken);
    applied(copied.controller(), saving(plain_path));
    expect(copied.files().writes() == 1 && state_of(copied) == core::SaveState::saved,
           "a .nibrc with errors can still be saved under another name");
}

// 名前を付けて `.nibrc` へ保存するときも同じ（無題の本文・まだ無い置き場）。
void verify_save_as_nibrc()
{
    Editing editing;
    editing.nibrc().place(false, false);
    applied(editing.controller(), app::InsertText{"set cursorlin"});
    applied(editing.controller(), saving(direct_path));
    expect(editing.files().writes() == 0 && state_of(editing) == core::SaveState::modified &&
               caret_line(editing) == 1 &&
               message_of(editing).find("cursorline") != std::string::npos,
           "saving an untitled text as .nibrc is checked too");
}

// 起動が読めない形（UTF-16・64 KiB 超）も断る。BOM つきの UTF-8 は通り、誤りの位置もずれない。
void verify_encodings()
{
    Editing wide;
    wide.nibrc().place(true, false);
    open_edited(wide, direct_path, "set nowrap\r\n");
    applied(wide.controller(), saving(direct_path, core::TextEncoding::utf16_le));
    expect(wide.files().writes() == 0 && message_of(wide).find("UTF-8") != std::string::npos,
           "a .nibrc is not saved as UTF-16");
    Editing marked;
    marked.nibrc().place(true, false);
    open_edited(marked, direct_path, broken);
    applied(marked.controller(), saving(direct_path, core::TextEncoding::utf8_bom));
    expect(marked.files().writes() == 0 && caret_line(marked) == 3 &&
               marked.controller().frame().caret.position.column.value == 5,
           "the caret lands on the error whatever the byte order mark adds");
    Editing large;
    large.nibrc().place(true, false);
    open_edited(large, direct_path, "\" " + std::string(core::nibrc_byte_limit, 'x'));
    applied(large.controller(), saving(direct_path));
    expect(large.files().writes() == 0 && message_of(large).find("64") != std::string::npos,
           "a .nibrc over the size limit is not saved");
}

// Ex の `:w` `:w!` は断って書かず、`:wq` は閉じない。
void verify_ex_saves()
{
    for (const std::string_view command : {"w", "w!", "wq", "x", "up"})
    {
        Editing editing;
        editing.nibrc().place(true, false);
        open_edited(editing, direct_path, broken);
        applied(editing.controller(), app::NewTab{});
        applied(editing.controller(), app::SwitchTab{0});
        const auto frame = run_ex(editing.controller(), std::string(command));
        expect(editing.files().writes() == 0 && frame.tabs.size() == 2 &&
                   state_of(editing) == core::SaveState::modified &&
                   message_of(editing).find("cursorline") != std::string::npos,
               "an Ex write of a .nibrc with an error writes nothing and closes nothing");
    }
}

// すべてのタブを書く: 見ている・脇のどちらの `.nibrc` も残し、ほかは書き、`:wqa` は閉じない。
void verify_every_tab()
{
    for (const std::size_t active : {std::size_t{0}, std::size_t{1}})
    {
        Editing editing;
        editing.nibrc().place(true, false);
        open_edited(editing, direct_path, broken);
        open_edited(editing, plain_path, "plain");
        applied(editing.controller(), app::SwitchTab{active});
        const auto delivered = editing.controller().apply(app::SaveEveryTab{.quit = true});
        expect(editing.files().writes() == 1 &&
                   editing.files().written_at(plain_path).has_value() &&
                   !delivered.window_quit.has_value() &&
                   message_of(editing).find(".nibrc") != std::string::npos,
               "saving every tab leaves only the .nibrc with errors and does not quit");
    }
    Editing applied_beside;
    applied_beside.nibrc().place(true, false);
    open_edited(applied_beside, direct_path, "set scrolloff=4\r\n");
    applied_beside.nibrc().serve("set scrolloff=4\r\n");
    applied(applied_beside.controller(), app::NewTab{});
    applied(applied_beside.controller(), app::SaveEveryTab{});
    expect(applied_beside.settings().writes() == 1 &&
               written_scrolloff(applied_beside) == std::optional{std::size_t{4}},
           "a .nibrc saved from a tab beside takes effect too");
}

// 外で変わった誤りのある `.nibrc` は、上書きするかを聞く前に断る。
void verify_refused_before_question()
{
    Editing editing;
    editing.nibrc().place(true, false);
    editing.files().hold_stamp(std::string(direct_path), app::FileStamp{1, 1});
    open_edited(editing, direct_path, broken);
    editing.files().hold_stamp(std::string(direct_path), app::FileStamp{2, 2});
    const auto delivered = editing.controller().apply(saving(direct_path));
    expect(!delivered.outside_question.has_value() && editing.files().writes() == 0,
           "a refused save asks nothing about changes made outside");
    auto over = saving(direct_path);
    over.guard = app::SaveGuard::overwrite;
    applied(editing.controller(), over);
    expect(editing.files().writes() == 0, "overwriting does not go past the check");
}

// 確かめずに終わる道（OS の終了の強行・描画の喪失）では、断られた本文を自動退避に残す。
void verify_kept_draft()
{
    Editing editing;
    editing.nibrc().place(true, false);
    open_edited(editing, direct_path, broken);
    applied(editing.controller(), saving(direct_path));
    applied(editing.controller(), app::EndSession{app::SessionEnd::rendering_lost});
    const auto &calls = editing.autosave().calls();
    expect(std::ranges::any_of(calls, [](const std::string &call)
                               { return call.starts_with("store "); }) &&
               std::ranges::find(calls, "clear") == calls.end(),
           "a forced end keeps the refused text in the autosave");
}

// 描画の喪失で頼む見ているタブだけの退避。書けた・書けない（置き場が無いも同じ結果）・時間切れ。
void verify_active_draft()
{
    Editing kept;
    kept.nibrc().place(true, false);
    applied(kept.controller(), app::InsertText{"other"});
    open_edited(kept, direct_path, broken);
    expect(kept.controller().keep_active_draft() &&
               kept.autosave().calls() == std::vector<std::string>{"store 1", "flush"},
           "keeping the draft stores only the tab shown and waits for it");
    expect(kept.controller().keep_active_draft() && kept.autosave().stored().size() == 1,
           "a draft already kept is not written again");
    Editing failed;
    applied(failed.controller(), app::InsertText{"text"});
    failed.autosave().fail(app::AutosaveId{0}, app::AutosaveFailure::location_unavailable);
    expect(!failed.controller().keep_active_draft(), "a draft that was not written is not kept");
    Editing slow;
    applied(slow.controller(), app::InsertText{"text"});
    slow.autosave().flush_returns(false);
    expect(!slow.controller().keep_active_draft(), "a draft that did not finish is not kept");
}

// 捨てると答えたタブだけは退避に残さず、ほかの未保存のタブは残す。
void verify_discarded_tab()
{
    Editing editing;
    applied(editing.controller(), app::InsertText{"dropped"});
    applied(editing.controller(), app::AutosaveTick{});
    applied(editing.controller(), app::NewTab{});
    applied(editing.controller(), app::InsertText{"kept"});
    applied(editing.controller(), app::EndSession{.reason = app::SessionEnd::rendering_lost,
                                                  .discarded_tabs = {app::AutosaveId{0}}});
    expect(editing.autosave().calls() == std::vector<std::string>{"store 0", "store 1", "flush"} &&
               editing.autosave().discarded() == std::vector{app::AutosaveId{0}} &&
               editing.autosave().clears() == 0,
           "a tab answered with no leaves no draft while the others are kept");
}

// 断った知らせは、その意図の配達にだけ載る（描けない窓では ui が箱で見せる）。
void verify_refusal_delivered()
{
    Editing editing;
    editing.nibrc().place(false, false);
    applied(editing.controller(), app::InsertText{"set cursorlin"});
    const auto refused = editing.controller().apply(saving(direct_path));
    const auto after = editing.controller().apply(app::InsertText{"e"});
    expect(refused.nibrc_refused.has_value() &&
               refused.nibrc_refused.value().text().find("cursorline") != std::string_view::npos &&
               !after.nibrc_refused.has_value(),
           "the refusal is delivered once with its reason");
}
} // namespace

void verify_nibrc_save_contracts()
{
    verify_refused_text();
    verify_save_refused();
    verify_save_applied();
    verify_settings_retry();
    verify_only_in_effect();
    verify_save_as_nibrc();
    verify_encodings();
    verify_ex_saves();
    verify_every_tab();
    verify_refused_before_question();
    verify_kept_draft();
    verify_active_draft();
    verify_discarded_tab();
    verify_refusal_delivered();
}
} // namespace nenenib::tests
