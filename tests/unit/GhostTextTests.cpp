// 契約 --completion-face のゴーストテキスト（Issue #2137・ADR 0200 の決定 1〜3・8・段 1 の受け入れ
// の筋）。ゴーストの字が Tab の確定で増える字と一致すること（通常モードの手で開いた面と自動の面、
// Vim の INSERT の自動の面の選ばない・↓ で選んだ後）、Vim の engine の補完の中・格子・巨大な行の
// 窓・行の途中・語の頭より前を置き換える候補・大小の違う候補・機能がオフでは出ないこと、録画と
// `.` と undo の中身が変わらないこと。替え玉 ScriptedLanguageServer だけを使い、窓も使わない。
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "CloseCompletion.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionGhost.hpp"
#include "CompletionStep.hpp"
#include "DisplayForm.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GhostText.hpp"
#include "GhostTextSupport.hpp"
#include "GiantLine.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "InsertText.hpp"
#include "LineView.hpp"
#include "MoveCaret.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "StepCompletion.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests::ghost
{
namespace app = nenenib::application;
namespace core = nenenib::core;

namespace
{
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
constexpr std::string_view capable_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":[".","->"]}}}})";

// 機能を名指しで置く（既定はオン・オフの側は `features=no_ghosttext`・D131 の (2)）。
[[nodiscard]] core::EditorSettings ghost_switched(core::EditorSettings settings, bool ghost)
{
    return core::feature_set(std::move(settings), core::EditorFeature::ghost_text, ghost);
}
} // namespace

SettingsReading plain_settings(bool ghost)
{
    return SettingsReading{std::optional<core::EditorSettings>{
        ghost_switched(core::default_editor_settings(), ghost)}};
}

SettingsReading lsp_settings(bool ghost, std::vector<core::MapRow> maps)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings.maps = std::move(maps);
    return SettingsReading{
        std::optional<core::EditorSettings>{ghost_switched(std::move(settings), ghost)}};
}

void capable(Editing &editing, bool vim, std::string_view content)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(content)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{capable_answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    if (vim)
    {
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    }
}

app::EditorFrame answered(Editing &editing, std::string_view result)
{
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), result);
    return editing.controller().apply_frame(app::WorkCompleted{});
}

app::EditorFrame typed(Editing &editing, std::string_view text)
{
    app::EditorFrame frame = editing.controller().frame();
    for (const char byte : text)
    {
        frame = editing.controller().apply_frame(app::InsertText{std::string(1, byte)});
    }
    return frame;
}

app::EditorFrame pressed(Editing &editing, std::string_view keys)
{
    app::EditorFrame frame = editing.controller().frame();
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        frame = editing.controller().apply_frame(app::VimKeyPress{key});
    }
    return frame;
}

app::EditorFrame opened(Editing &editing)
{
    return editing.controller().apply_frame(app::OpenCompletion{});
}

app::EditorFrame stepped(Editing &editing, app::CompletionStep step)
{
    return editing.controller().apply_frame(app::StepCompletion{step});
}

std::string ghost_of(const app::EditorFrame &frame)
{
    return frame.ghost.has_value() ? frame.ghost.value().text : "<none>";
}

std::string text_of(Editing &editing)
{
    return applied(editing.controller(), app::WorkCompleted{});
}

bool ordinary_tab_adds_ghost(Editing &editing, const app::EditorFrame &frame)
{
    const std::string before = text_of(editing);
    if (!frame.ghost.has_value() ||
        !editing.controller().completion_commits(app::CompletionCommitKey::tab))
    {
        return false;
    }
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    const bool added = text_of(editing) == before + frame.ghost.value().text;
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    return added && text_of(editing) == before;
}

namespace
{
// 2 行目の頭（文字 0）から置き換える候補。語の頭（`x.` の後ろ）より前から始まる。
constexpr std::string_view before_origin_item =
    R"([{"label":"good","textEdit":{"range":{"start":{"line":1,"character":0},"end":{"line":1,"character":2}},"newText":"x.good"}}])";

void verify_remainder()
{
    expect(app::ghost_remainder("em", "empty") == std::optional<std::string>{"pty"} &&
               app::ghost_remainder("", "a\nb") == std::optional<std::string>{"a"} &&
               app::ghost_remainder("x", "xa\r\nb") == std::optional<std::string>{"a"},
           "the ghost is the rest of the inserted text after the typed bytes, first line only");
    expect(!app::ghost_remainder("Em", "empty").has_value() &&
               !app::ghost_remainder("size", "size").has_value() &&
               !app::ghost_remainder("x", "x\nmore").has_value() &&
               !app::ghost_remainder("abc", "ab").has_value(),
           "no ghost for a case difference, an empty rest or text that does not start with it");
    expect(app::ghost_remainder("", "a\tb") == std::optional<std::string>{"a"} &&
               app::ghost_remainder("f", "fo\x01o") == std::optional<std::string>{"o"} &&
               !app::ghost_remainder("", "\tb").has_value() &&
               !app::ghost_remainder("x", "x\x7Fy").has_value(),
           "the ghost stops before a Tab or a control character and is empty before one");
}

// 通常モードの手で開いた面: 先頭の残りを出し、↓ で選んだ行の残りに変わる。どちらも Tab で増える
// 字と同じ。既定の設定では出し（D131 の (2)・既定オン）、機能を切ると出さない。
void verify_ordinary_by_hand()
{
    Editing off(plain_settings(false));
    static_cast<void>(off.controller().apply(app::VisibleLines{shown_lines}));
    static_cast<void>(typed(off, "alpha beta alto al"));
    const auto plain = opened(off);
    expect(plain.completion.has_value() && !plain.ghost.has_value(),
           "the face shows no ghost with the feature off");

    Editing defaults(
        SettingsReading{std::optional<core::EditorSettings>{core::default_editor_settings()}});
    static_cast<void>(defaults.controller().apply(app::VisibleLines{shown_lines}));
    static_cast<void>(typed(defaults, "alpha beta alto al"));
    expect(core::feature_cost(core::EditorFeature::ghost_text).default_on &&
               ghost_of(opened(defaults)) == "pha",
           "the ghost is on by default and shows with the default settings");

    Editing editing(plain_settings(true));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    static_cast<void>(typed(editing, "alpha beta alto al"));
    const auto face = opened(editing);
    expect(ghost_of(face) == "pha" &&
               face.ghost.value_or(app::GhostText{}).line == face.caret.position.line,
           "a face opened by hand shows the rest of the first row on the caret line");
    expect(ordinary_tab_adds_ghost(editing, face), "Tab adds exactly the ghost text");
    static_cast<void>(opened(editing));
    const auto down = stepped(editing, app::CompletionStep::next);
    expect(ghost_of(down) == "to" && ordinary_tab_adds_ghost(editing, down),
           "Down moves the ghost to the chosen row and Tab adds it");
    static_cast<void>(opened(editing));
    const auto narrowed = typed(editing, "p");
    expect(ghost_of(narrowed) == "ha", "typing narrows the ghost");
    const auto closed = editing.controller().apply_frame(app::CloseCompletion{});
    expect(!closed.ghost.has_value(), "a closed face shows no ghost");

    Editing same(plain_settings(true));
    static_cast<void>(typed(same, "ab ab"));
    const auto spelled = opened(same);
    expect(spelled.completion.has_value() && !spelled.ghost.has_value(),
           "a candidate spelled as the typed word shows no ghost");
}

// 行の途中（キャレットの後ろに字がある）では面が出ていても出さない。
void verify_not_line_end()
{
    Editing editing(plain_settings(true));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    static_cast<void>(typed(editing, "alpha al)"));
    applied(editing.controller(), app::MoveCaret{core::CaretMotion::previous_character,
                                                 core::SelectionAnchoring::collapse});
    const auto face = opened(editing);
    expect(face.completion.has_value() && !face.ghost.has_value(),
           "no ghost when the caret is not at the line end");
}

// 通常モードの自動の面（triggerCharacters）: 選ばずに出すときは先頭の残り、打ち続けると絞る。
// textEdit が語の頭より前から始まる候補は出さない。
void verify_ordinary_triggered()
{
    Editing editing(lsp_settings(true));
    capable(editing, false);
    static_cast<void>(typed(editing, "x."));
    const auto shown = answered(editing, three_items);
    expect(ghost_of(shown) == "empty", "an automatic face shows the whole top candidate");
    const auto first = typed(editing, "s");
    const auto narrowed = typed(editing, "w");
    expect(ghost_of(first) == "ize" && ghost_of(narrowed) == "ap" &&
               ordinary_tab_adds_ghost(editing, narrowed),
           "typing on an automatic face narrows the ghost and Tab adds it");

    Editing folded(lsp_settings(true));
    capable(folded, false);
    static_cast<void>(typed(folded, "x."));
    static_cast<void>(answered(folded, R"([{"label":"Size"}])"));
    const auto upper = typed(folded, "s");
    expect(upper.completion.has_value() && !upper.ghost.has_value(),
           "a candidate that differs in case from the typed word shows no ghost");

    Editing before(lsp_settings(true));
    capable(before, false);
    static_cast<void>(typed(before, "x."));
    const auto edit = answered(before, before_origin_item);
    expect(edit.completion.has_value() && !edit.ghost.has_value(),
           "a candidate whose text edit starts before the word start shows no ghost");
}

// 格子と巨大な行の窓では面が出ていても出さない（ADR 0140）。
void verify_grid_and_giant()
{
    Editing grid(plain_settings(true));
    static_cast<void>(grid.controller().apply(
        app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}}));
    static_cast<void>(typed(grid, "alpha al"));
    static_cast<void>(grid.controller().apply(app::SelectDisplay{core::DisplayForm::grid}));
    const auto gridded = opened(grid);
    expect(gridded.display == core::DisplayForm::grid && gridded.completion.has_value() &&
               !gridded.ghost.has_value(),
           "no ghost in the grid display");

    Editing giant(plain_settings(true));
    static_cast<void>(giant.controller().apply(
        app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}}));
    giant.files().hold_at(std::string(source_path),
                          Bytes{std::string(core::giant_line_threshold + 10, 'q') + " alpha al"});
    applied(giant.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    static_cast<void>(giant.controller().apply(app::SelectDisplay{core::DisplayForm::text}));
    applied(giant.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    const auto windowed = opened(giant);
    const bool active = std::ranges::any_of(windowed.lines, [](const app::LineView &line)
                                            { return line.window.active; });
    expect(active && windowed.completion.has_value() && !windowed.ghost.has_value(),
           "no ghost on a giant line shown through its window");
}

// Vim の INSERT の自動の面: 選ばずに出すと先頭の残り、↓ で選ぶとその行の残り、Tab で同じ字が入る。
// Ctrl-n で engine の補完へ移ると出さない。`.` の記録・undo は機能がオフのときと同じ。
void verify_vim()
{
    Editing editing(lsp_settings(true));
    capable(editing, true);
    static_cast<void>(pressed(editing, "ox."));
    const auto shown = answered(editing, three_items);
    expect(ghost_of(shown) == "empty", "a Vim automatic face shows the top candidate");
    const auto down = stepped(editing, app::CompletionStep::next);
    const auto second = stepped(editing, app::CompletionStep::next);
    expect(ghost_of(down) == "empty" && ghost_of(second) == "size",
           "Down on a Vim automatic face moves the ghost to the chosen row");
    static_cast<void>(pressed(editing, "<Tab>"));
    expect(vim_body(editing.controller().frame()) == "int main() {}\nx.size\n",
           "Tab puts the ghost text in");
    static_cast<void>(pressed(editing, "<Esc>"));
    expect(dot_record_is(editing.controller().vim_state(), std::nullopt, "ox.size<Esc>"),
           "the dot record is the typed text and the committed word");
    static_cast<void>(pressed(editing, "u"));
    expect(vim_body(editing.controller().frame()) == "int main() {}\n",
           "the insert is one undo unit");

    static_cast<void>(pressed(editing, "oy."));
    static_cast<void>(answered(editing, three_items));
    const auto engine = pressed(editing, "<C-n>");
    expect(engine.completion.has_value() && !engine.ghost.has_value(),
           "no ghost once Ctrl-n moves the face into the engine's completion");
    static_cast<void>(pressed(editing, "<Esc>"));

    Editing hand(lsp_settings(true));
    capable(hand, true);
    const auto by_hand = pressed(hand, "omain ma<C-n>");
    expect(!by_hand.ghost.has_value(), "no ghost on a face opened by hand with Ctrl-n");

    Editing before(lsp_settings(true));
    capable(before, true);
    static_cast<void>(pressed(before, "ox."));
    const auto edit = answered(before, before_origin_item);
    expect(edit.completion.has_value() && !edit.ghost.has_value(),
           "a Vim candidate whose text edit starts before the word start shows no ghost");
}
} // namespace
} // namespace nenenib::tests::ghost

namespace nenenib::tests
{
void verify_ghost_text()
{
    ghost::verify_remainder();
    ghost::verify_ordinary_by_hand();
    ghost::verify_not_line_end();
    ghost::verify_ordinary_triggered();
    ghost::verify_grid_and_giant();
    ghost::verify_vim();
    verify_ghost_text_cases();
}
} // namespace nenenib::tests
