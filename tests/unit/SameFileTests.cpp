// 同じファイルを別の綴りで開く（#2352・ADR 0056 の 2026-12-18 の追補）。読みの port が添える実体の
// 名前（FileIdentity）が同じなら、新しいタブを作らずそのタブへ移って 1 行知らせ、移った先の本文・
// undo・未保存を変えない。まだ読んでいなかったタブは畳まずに知らせ、2 つのタブの `:wa` は書く直前の
// 確かめ（ADR 0202・#2351）が守る。替え玉の port だけを使い、OS には触れない（ARC-007）。
#include "Scopes.hpp"

#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "FilePath.hpp"
#include "FileStamp.hpp"
#include "LineNumber.hpp"
#include "OpenDocument.hpp"
#include "ReloadDocument.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionTab.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "SwitchTab.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WriteNaming.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using app::FileStamp;

constexpr FileStamp opened_stamp{6, 100};
constexpr std::string_view typed = "C:\\work\\s.txt";
constexpr std::string_view linked = "C:\\link\\S.TXT";
constexpr std::string_view real = "C:\\real\\s.txt";
constexpr std::string_view other = "C:\\work\\o.txt";

[[nodiscard]] core::FilePath path_of(std::string_view text)
{
    return core::FilePath::parse(text).value();
}

[[nodiscard]] std::string message(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : "";
}

[[nodiscard]] std::string same_file_line(const app::EditorController &controller,
                                         std::string_view shown)
{
    return core::ui_text_filled(core::UiMessage::notice_same_file_open,
                                controller.display_language(), {shown});
}

// s.txt を typed の綴りで開いて未保存にし、o.txt を開いて前に出す。どの綴りの s.txt も中身は同じ。
void open_both(Editing &editing)
{
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{vim_visible_lines});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    for (const std::string_view spelling : {typed, linked})
    {
        editing.files().hold_at(std::string(spelling), Bytes{"s-orig"});
        editing.reads().identity_at(std::string(spelling), std::string(real));
    }
    editing.files().hold_at(std::string(other), Bytes{"o-orig"});
    editing.reads().identity_at(std::string(other), std::string(other));
    applied(controller, app::OpenDocument{path_of(typed)});
    vim_replay(controller, "A!<Esc>");
    applied(controller, app::OpenDocument{path_of(other)});
}

// 別の綴りで開くと s.txt のタブへ移り、1 行知らせる。読んだ本文は捨て、今の本文・未保存・undo は
// 残る。綴りの文字列で同じと分かる開き方（同じ綴り）と、知らせの他は同じ結果になる。
void verify_open_moves_to_the_tab()
{
    Editing same;
    open_both(same);
    const auto by_spelling = same.controller().apply_frame(app::OpenDocument{path_of(typed)});
    Editing aliased;
    open_both(aliased);
    auto &controller = aliased.controller();
    const std::size_t reads = aliased.reads().requests().size();
    const auto moved = controller.apply_frame(app::OpenDocument{path_of(linked)});
    expect(moved.tabs.size() == 2 && moved.active_tab == 0 &&
               moved.active_tab == by_spelling.active_tab &&
               moved.tabs.size() == by_spelling.tabs.size(),
           "opening the same file under another spelling moves to its tab like the same spelling");
    expect(vim_body(moved) == "s-orig!" && moved.document.save_state == core::SaveState::modified &&
               moved.document.path == std::optional{path_of(typed)},
           "the tab keeps its unsaved body and its own spelling; the bytes read are dropped");
    expect(message(moved) == same_file_line(controller, typed) &&
               message(by_spelling) != same_file_line(controller, typed),
           "only the other spelling says the file is already open, with the tab's spelling");
    expect(aliased.reads().requests().size() == reads + 1,
           "the other spelling is read once (its name is only known from the read)");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "s-orig" &&
               controller.frame().document.save_state == core::SaveState::saved,
           "the undo of the tab is kept");
}

// 実体の名前が違う（ハードリンクの 2 つの名前は実パスが違う）か、名前を持たない読みは今までどおり
// 別のタブになる。
void verify_other_files_stay_apart()
{
    Editing editing;
    open_both(editing);
    auto &controller = editing.controller();
    const std::string hard = "C:\\real\\hard.txt";
    editing.files().hold_at(hard, Bytes{"s-orig"});
    editing.reads().identity_at(hard, hard);
    const auto hard_open = controller.apply_frame(app::OpenDocument{path_of(hard)});
    expect(hard_open.tabs.size() == 3 && message(hard_open) != same_file_line(controller, typed),
           "a hard link (another final path) opens its own tab");
    const std::string unnamed = "C:\\share\\s.txt";
    editing.files().hold_at(unnamed, Bytes{"s-orig"});
    const auto plain = controller.apply_frame(app::OpenDocument{path_of(unnamed)});
    expect(plain.tabs.size() == 4, "a read without a final path falls back to the spelling");
}

// 2 つの枠: もう 1 つの枠が s.txt を見ている間に別の綴りで開いても、同じ綴りで開いたときと同じ
// 帯と枠になる。
void verify_split_panes()
{
    const auto opened = [](std::string_view spelling)
    {
        Editing editing;
        open_both(editing);
        auto &controller = editing.controller();
        applied(controller, app::SwitchTab{0});
        static_cast<void>(controller.apply(app::SplitPane{core::SplitLayout::vertical}));
        applied(controller, app::SwitchTab{1});
        const auto frame = controller.apply_frame(app::OpenDocument{path_of(spelling)});
        return std::pair{frame.tabs.size() * 100 + frame.active_tab,
                         std::pair{vim_body(frame), frame.layout == core::SplitLayout::vertical}};
    };
    expect(opened(typed) == opened(linked),
           "with two panes the other spelling lands like the same spelling");
}

[[nodiscard]] app::SessionTab session_tab(std::string_view path, std::size_t rank)
{
    return app::SessionTab{path_of(path), core::TextPosition{core::LineNumber{1}, core::Column{1}},
                           core::LineNumber{1}, rank};
}

// 前回の一覧 [typed, other, linked]（other が前・両端はまだ読んでいない）。どの綴りも同じディスクの
// ファイル（印と書いた中身を共有）。
void hold_restored(ScriptedFiles &files)
{
    const std::string disk = "C:\\disk\\s.txt";
    files.alias(std::string(typed), disk);
    files.alias(std::string(linked), disk);
    files.hold_at(disk, Bytes{"s-orig"});
    files.hold_stamp(disk, opened_stamp);
    files.hold_at(std::string(other), Bytes{"o-orig"});
}

// まだ読んでいなかったタブを読んで同じ実体と分かっても、タブは畳まずに知らせる。2 つとも直して
// `:wa` すると、書くのは左の 1 つだけで、もう 1 つは書く直前の確かめが外の変更と見て残す（黙って
// 上書きしない・#2351）。
void verify_restored_tabs()
{
    Editing editing(
        SessionReading{std::optional<app::Session>{app::Session{
            {session_tab(typed, 1), session_tab(other, 0), session_tab(linked, 2)}, 1}}},
        hold_restored);
    auto &controller = editing.controller();
    applied(controller, app::VisibleLines{vim_visible_lines});
    applied(controller, app::SelectEditMode{core::EditMode::vim});
    for (const std::string_view spelling : {typed, linked})
    {
        editing.reads().identity_at(std::string(spelling), std::string(real));
        editing.reads().stamp_at(std::string(spelling), opened_stamp);
    }
    applied(controller, app::SwitchTab{0});
    vim_replay(controller, "A0<Esc>");
    const auto reached = controller.apply_frame(app::SwitchTab{2});
    expect(reached.tabs.size() == 3 && reached.active_tab == 2 &&
               message(reached) == same_file_line(controller, typed),
           "a restored tab found to be the same file stays open and says so once");
    vim_replay(controller, "A2<Esc>");
    const auto after = run_ex(controller, "wa");
    const auto on_disk = editing.files().written_at("C:\\disk\\s.txt");
    applied(controller, app::SwitchTab{0});
    const std::string left = vim_body(controller.frame());
    expect(on_disk == std::optional<std::string>{"s-orig0"} && left == "s-orig0" &&
               after.tabs.at(0).save_state == core::SaveState::saved &&
               after.tabs.at(2).save_state == core::SaveState::modified,
           ":wa writes only the left tab; the pre-write check keeps the other one unsaved");
}
// 別の綴り（spelling）で開いたら、今の s.txt のタブへ移ったか（帯が増えず、そのタブが前）。
[[nodiscard]] bool lands_on_s(Editing &editing, std::string_view spelling,
                              std::string_view identity)
{
    editing.files().hold_at(std::string(spelling), Bytes{"s-orig"});
    editing.reads().identity_at(std::string(spelling), std::string(identity));
    const std::size_t before = editing.controller().frame().tabs.size();
    const auto frame = editing.controller().apply_frame(app::OpenDocument{path_of(spelling)});
    return frame.tabs.size() == before && frame.active_tab == 0;
}

[[nodiscard]] app::SaveDocument save_to(std::string_view path)
{
    return app::SaveDocument{path_of(path), core::TextEncoding::utf8};
}

// 保存の後の覚えは書いた後の実体の名前（#2352 のレビュー 3・4）。名前を付けて保存した文書は、
// 新しい名前を別の綴りで開くとそのタブへ移る。同じ綴りの保存でも、書いた後の名前が替われば（リンクの
// 行き先が替わった）新しい名前で照合する。名前を頼むのは文書の保存だけ（レビュー 6）。
void verify_saves_learn_identity()
{
    Editing editing;
    open_both(editing);
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{0});
    editing.files().identify_writes("C:\\work\\new.txt", "C:\\real\\new.txt");
    applied(controller, save_to("C:\\work\\new.txt"));
    expect(editing.files().write_naming() == app::WriteNaming::wanted,
           "a document save asks the port for the placed name's identity");
    expect(lands_on_s(editing, "C:\\link\\NEW.TXT", "C:\\real\\new.txt"),
           "after save-as, the new file under another spelling moves to the saved tab");
    editing.files().identify_writes("C:\\work\\new.txt", "C:\\moved\\new.txt");
    applied(controller, save_to("C:\\work\\new.txt"));
    expect(lands_on_s(editing, "C:\\other\\new.txt", "C:\\moved\\new.txt"),
           "a same-spelling save takes the identity the write found");
    expect(!lands_on_s(editing, "C:\\stale\\new.txt", "C:\\real\\new.txt"),
           "the identity from before the save no longer matches");
}

// 読み直しは実体の名前も読み直す（リンクの行き先が替わった後・#2352 のレビュー 4）。
void verify_reload_learns_identity()
{
    Editing editing;
    open_both(editing);
    auto &controller = editing.controller();
    applied(controller, app::SwitchTab{0});
    editing.reads().identity_at(std::string(typed), "C:\\real2\\s.txt");
    applied(controller, app::ReloadDocument{});
    expect(lands_on_s(editing, "C:\\new\\s.txt", "C:\\real2\\s.txt"),
           "after a reload, the new target under another spelling moves to the tab");
    expect(!lands_on_s(editing, "C:\\old\\s.txt", real),
           "the identity read before the reload no longer matches");
}
} // namespace

void verify_same_file_scope()
{
    verify_open_moves_to_the_tab();
    verify_other_files_stay_apart();
    verify_split_panes();
    verify_restored_tabs();
    verify_saves_learn_identity();
    verify_reload_learns_identity();
}
} // namespace nenenib::tests
