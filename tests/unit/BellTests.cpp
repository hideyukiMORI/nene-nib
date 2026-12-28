// Issue #789 / ADR 0153。断りの音は入力行の確定とファイル操作の失敗だけが鳴らし、鍵の失敗と
// 情報の知らせは鳴らさない。替え玉 ScriptedBell の回数だけを見る（OS の音は鳴らさない）。
#include "AutosaveFailure.hpp"
#include "AutosaveId.hpp"
#include "AutosaveTick.hpp"
#include "CommandText.hpp"
#include "Editing.hpp"
#include "FileBookmarksFailure.hpp"
#include "FileFailure.hpp"
#include "FileHistory.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SettingsFailure.hpp"
#include "SettingsIssue.hpp"
#include "StoreVimRegister.hpp"
#include "SubmitCommand.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "ToggleBookmark.hpp"
#include "VimRegister.hpp"
#include "VimRegisterKind.hpp"
#include "VimRegisterText.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <expected>
#include <string>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;

[[nodiscard]] std::string notice(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string("none");
}

void prepare_vim(Editing &editing)
{
    applied(editing.controller(), app::VisibleLines{vim_visible_lines});
    editing.files().hold(Bytes{"alpha\n"});
    applied(editing.controller(), app::OpenDocument{sample_path()});
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

// 決定 1 (a)・2: 入力行の確定の断りは 1 回鳴り、同じ報せでも鍵の失敗と情報の知らせは鳴らない。
void verify_input_line_refusals()
{
    Editing editing;
    prepare_vim(editing);
    auto &controller = editing.controller();
    const std::size_t start = editing.bell().rings();
    expect(start == 0, "starting and opening never ring");

    auto frame = run_ex(controller, "nosuchcommand");
    expect(notice(frame) == "Unknown command" && editing.bell().rings() == 1,
           "an unknown Ex command (Vim E492) rings once");

    frame = run_ex(controller, "noh");
    expect(editing.bell().rings() == 1, ":noh is not a refusal and does not ring");

    vim_replay(controller, "/zzz<CR>");
    expect(notice(controller.frame()).starts_with("E486") && editing.bell().rings() == 2,
           "a confirmed search without a match (E486) rings once");
    vim_replay(controller, "n");
    expect(notice(controller.frame()).starts_with("E486") && editing.bell().rings() == 2,
           "the same E486 from the n key does not ring");

    vim_replay(controller, "$l");
    expect(editing.bell().rings() == 2, "l at the end of the line does not ring");
    vim_replay(controller, "u");
    expect(editing.bell().rings() == 2, "u at the oldest change does not ring");

    frame = run_ex(controller, "tabnext 9");
    expect(notice(frame).starts_with("E475") && editing.bell().rings() == 3,
           ":tabnext beyond the tabs (E475) rings once");

    vim_replay(controller, "A!<Esc>");
    frame = run_ex(controller, "q");
    expect(notice(frame).starts_with("E37") && editing.bell().rings() == 4,
           ":q with unsaved changes (E37) rings once");
}

// マクロの中の `:` の確定も同じ確定の道なので鳴る（ADR 0153 の結果）。`:` の入力は録られないので、
// 範囲を歩けずに断った行も 1 回だけ鳴る（#2343）。
void verify_refused_range_refusals()
{
    Editing editing;
    prepare_vim(editing);
    auto &controller = editing.controller();
    vim_replay(controller, ":/zz/foo<CR>");
    expect(notice(controller.frame()).starts_with("E486") && editing.bell().rings() == 1,
           "a refused line whose range search fails (E486) rings once");
    vim_replay(controller, ":/zz/noh<CR>");
    expect(notice(controller.frame()).starts_with("E481") && editing.bell().rings() == 2,
           "a line address before a command without a range (E481) rings once");
}

// `:let @a = ":nosuch<CR>"` に当たる意図でレジスタに置いてから再生する。
void verify_replayed_refusals()
{
    Editing editing;
    prepare_vim(editing);
    auto &controller = editing.controller();
    applied(controller,
            app::StoreVimRegister{
                'a', core::VimRegister{core::vim_register_text(vim_keys_of(":nosuch<CR>")),
                                       core::VimRegisterKind::characters}});
    vim_replay(controller, "@a");
    expect(notice(controller.frame()) == "Unknown command" && editing.bell().rings() == 1,
           "the refused : replayed from a macro rings once");
}

// layout の契約の破れの知らせ（鍵を拒否する 1 行）は使う人の断りではないので鳴らさない。
void verify_inconsistent_layout_is_quiet()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{3, core::TextViewGeometry{80, 20, 96}});
    applied(controller, app::InsertText{"abcdefghijklmnopqrstuvwxyz"});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    vim_replay(controller, "0");
    editing.text_layouts().misnumber_rows();
    vim_replay(controller, "gj");
    expect(notice(controller.frame()).starts_with("内部の不整合") && editing.bell().rings() == 0,
           "a broken layout round trip shows its notice without ringing");
}

// 決定 1 (b): `:w` の失敗（E13）は 1 回鳴る。成功の「Written」は鳴らない。
void verify_write_refusals()
{
    Editing editing;
    prepare_vim(editing);
    auto &controller = editing.controller();
    editing.files().resolve_to(core::FilePath::parse("C:\\other\\next.txt").value());
    editing.files().refuse_writes(app::FileFailure::already_exists);
    auto frame = run_ex(controller, "w next.txt");
    expect(notice(frame) == "E13: File exists" && editing.bell().rings() == 1,
           ":w onto an existing file (E13) rings once");

    Editing written;
    prepare_vim(written);
    frame = run_ex(written.controller(), "w");
    expect(notice(frame) == "Written" && written.bell().rings() == 0, "a written file is quiet");
}

// 決定 1 (b): 一覧から開けなかったファイルと自動退避の失敗は 1 回鳴る。
void verify_file_refusals()
{
    Editing editing;
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{10});
    app::FileHistory history;
    history.files.push_back(core::FilePath::parse("C:\\docs\\gone.txt").value());
    editing.history().serve(history);
    applied(controller, app::OpenCommandPalette{});
    applied(controller, app::CommandText{"@gone"});
    const auto frame = controller.apply_frame(app::SubmitCommand{});
    expect(notice(frame) == "開けませんでした: gone.txt" && editing.bell().rings() == 1,
           "a listed file that cannot be opened rings once");

    Editing saving;
    auto &autosaving = saving.controller();
    applied(autosaving, app::VisibleLines{10});
    applied(autosaving, app::InsertText{"a"});
    applied(autosaving, app::AutosaveTick{});
    saving.autosave().fail(app::AutosaveId{0}, app::AutosaveFailure::unwritable);
    expect(notice(autosaving.apply_frame(app::WorkCompleted{})) == "自動退避できませんでした" &&
               saving.bell().rings() == 1,
           "a failed autosave rings once");
}

// 設計席の答え（#789）: 使う人の操作の後の保存の失敗（ブックマーク・設定）は鳴り、ブックマークの
// 読みの失敗は鳴らない。
void verify_save_refusals()
{
    Editing reading;
    prepare_vim(reading);
    reading.bookmarks().serve(std::unexpected(app::FileBookmarksFailure::malformed));
    auto frame = reading.controller().apply_frame(app::ToggleBookmark{});
    expect(notice(frame) == "ブックマークを読めませんでした" && reading.bell().rings() == 0,
           "an unreadable bookmark list does not ring");

    Editing writing;
    prepare_vim(writing);
    writing.bookmarks().fail(app::FileBookmarksFailure::unwritable);
    frame = writing.controller().apply_frame(app::ToggleBookmark{});
    expect(notice(frame) == "ブックマークを保存できませんでした" && writing.bell().rings() == 1,
           "a bookmark that cannot be saved rings once");

    Editing settings;
    prepare_vim(settings);
    settings.settings().fail(app::SettingsIssue{app::SettingsFailure::unwritable});
    frame = run_ex(settings.controller(), "set fontsize=20");
    expect(notice(frame) == "設定を保存できませんでした" && settings.bell().rings() == 1,
           "settings that cannot be saved after :set ring once");
}
} // namespace

void verify_bell_contracts()
{
    verify_save_refusals();
    verify_replayed_refusals();
    verify_inconsistent_layout_is_quiet();
    verify_input_line_refusals();
    verify_refused_range_refusals();
    verify_write_refusals();
    verify_file_refusals();
}
} // namespace nenenib::tests
