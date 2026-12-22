// scope `--tab-drag`（#2437・ADR 0056 の 2026-12-22 の追補）: 帯のタブのドラッグの並べ替え。落ちる
// 位置の純関数（core の tab_drag_destination と tab_drag_edge）と、意図 DragTab が `:tabmove` と
// 同じ with_tab_moved の 1 本を通ること（使った順・まだ読んでいないタブ・Vim の待ちと undo と
// 録画・全面プレビュー）。ui の押しとしきい値と Esc は窓の試験 `nib_window_tests --tab-drag`。
#include "AutosaveId.hpp"
#include "CloseTab.hpp"
#include "Column.hpp"
#include "DragTab.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFrame.hpp"
#include "EndSession.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "LineNumber.hpp"
#include "NewTab.hpp"
#include "OpenDocument.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedSession.hpp"
#include "SelectEditMode.hpp"
#include "Session.hpp"
#include "SessionEnd.hpp"
#include "SessionTab.hpp"
#include "SettleRecentTab.hpp"
#include "SwitchTab.hpp"
#include "TabStep.hpp"
#include "TestSupport.hpp"
#include "TextPosition.hpp"
#include "TitleBarInput.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarWidth.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::tests
{
namespace
{
using nenenib::application::AutosaveId;
using nenenib::application::CloseTab;
using nenenib::application::DragTab;
using nenenib::application::EditorController;
using nenenib::application::EditorFrame;
using nenenib::application::OpenDocument;
using nenenib::application::SettleRecentTab;
using nenenib::application::SwitchTab;
using nenenib::application::VisibleLines;
using nenenib::application::WalkRecentTab;
using nenenib::core::FilePath;
using nenenib::core::TitleBarInput;

// 幅 1200 DIP（96 DPI）の帯。4 本はタブの幅 200・間 2・左端 8（中央は 108 310 512 714）。
[[nodiscard]] nenenib::core::TitleBarLayout band_of(std::size_t tabs, std::size_t scroll_dips)
{
    return nenenib::core::title_bar_layout(
        TitleBarInput{1200, 96, tabs, 0, static_cast<std::int32_t>(scroll_dips), std::nullopt});
}

// 隣の中央を越えたときだけ 1 つ動き、入れ替えた後の同じ点は戻りの判定を越えない（決定 2）。
void verify_destination()
{
    using nenenib::core::tab_drag_destination;
    const auto four = band_of(4, 0);
    expect(tab_drag_destination(four, 1, 310) == 1 && tab_drag_destination(four, 1, 512) == 1 &&
               tab_drag_destination(four, 1, 513) == 2,
           "the dragged tab moves right only past the right neighbor's center");
    expect(tab_drag_destination(four, 2, 513) == 2 && tab_drag_destination(four, 2, 311) == 2 &&
               tab_drag_destination(four, 2, 309) == 1,
           "after a swap the same point does not swing back until it passes the other center");
    expect(tab_drag_destination(four, 0, 5000) == 3 && tab_drag_destination(four, 3, -5000) == 0,
           "far outside the band the tab goes to the end");
    expect(tab_drag_destination(four, 7, 300) == 7 &&
               tab_drag_destination(band_of(1, 0), 0, 900) == 0,
           "a position outside the band and the only tab stay where they are");
    // あふれた帯（9 本・タブの幅 120・中央は 68 + 122 × 位置）。見えていないタブの中央は越えない。
    const auto nine = band_of(9, 0);
    expect(tab_drag_destination(nine, 0, 5000) == 7 && tab_drag_destination(nine, 0, 923) == 7,
           "past the right end of an overflowing band the last visible center is the limit");
    const auto scrolled = band_of(9, 150);
    expect(tab_drag_destination(scrolled, 8, -5000) == 1,
           "past the left end of a scrolled band the first visible center is the limit");
    using nenenib::core::tab_drag_edge;
    expect(tab_drag_edge(nine, 7) == -1 && tab_drag_edge(nine, 954) == 1 &&
               tab_drag_edge(nine, 500) == 0 && tab_drag_edge(band_of(4, 0), 5000) == 0,
           "only an overflowing band scrolls, toward the side the pointer left");
}

[[nodiscard]] FilePath drag_path(std::string_view name)
{
    auto parsed = FilePath::parse("C:\\work\\" + std::string(name) + ".txt");
    expect(parsed.has_value(), "the tab drag path parses");
    return std::move(parsed).value();
}

void hold_four(ScriptedFiles &files)
{
    for (const std::string_view name : {"a", "b", "c", "d"})
    {
        files.hold_at("C:\\work\\" + std::string(name) + ".txt", Bytes{std::string(name)});
    }
}

// a b c d の 4 本を開く。アクティブは右端の d。
void open_four(Editing &editing)
{
    hold_four(editing.files());
    applied(editing.controller(), VisibleLines{10});
    for (const std::string_view name : {"a", "b", "c", "d"})
    {
        applied(editing.controller(), OpenDocument{drag_path(name)});
    }
}

// 帯の位置 from のタブ（退避番号で名指し）を位置 to へ動かす意図。
[[nodiscard]] DragTab drag(const EditorController &controller, std::size_t from, std::size_t to)
{
    const auto &ids = controller.tab_ids();
    expect(from < ids.size(), "the dragged tab is on the band");
    return DragTab{from < ids.size() ? ids.at(from) : AutosaveId{0}, to};
}

// 帯を「名前…>アクティブ」で読む。
[[nodiscard]] std::string band(const EditorFrame &frame)
{
    std::string text;
    for (const auto &tab : frame.tabs)
    {
        std::string title(tab.title.text());
        if (title.ends_with(".txt"))
        {
            title.resize(title.size() - 4);
        }
        text += title + " ";
    }
    return text + ">" + std::to_string(frame.active_tab);
}

// 押したタブ（アクティブ）だけが動き、使った順は変えない（決定 1・4）。
void verify_drag_moves_active_tab()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{2});
    applied(controller, SwitchTab{1});
    // 使った順: b（今）→ c → d → a。
    expect(band(controller.apply_frame(drag(controller, 1, 2))) == "a c b d >2" &&
               band(controller.apply_frame(drag(controller, 2, 3))) == "a c d b >3",
           "dragging b to the right swaps it one place at a time");
    expect(band(controller.apply_frame(drag(controller, 3, 0))) == "b a c d >0",
           "a drag can land at the start of the band");
    expect(band(controller.apply_frame(drag(controller, 2, 3))) == "b a c d >0" &&
               band(controller.apply_frame(drag(controller, 0, 9))) == "b a c d >0",
           "a drag of a tab that is not active or outside the band changes nothing");
    applied(controller, WalkRecentTab{nenenib::core::TabStep::next});
    const auto walked = controller.apply_frame(SettleRecentTab{});
    expect(band(walked) == "b a c d >2",
           "the recency keeps its order across drags and Ctrl+Tab still goes to c");
}

// ドラッグの途中に掴んだタブが閉じた（帯の中ボタンも Ctrl+W も controller には CloseTab）。右隣が
// 同じ位置に入ってアクティブになっても、掴んだタブの番号の DragTab は何も動かさない（#2439 の
// レビュー）。
void verify_drag_after_close()
{
    Editing editing;
    open_four(editing);
    EditorController &controller = editing.controller();
    applied(controller, SwitchTab{1});
    const DragTab grabbed_b = drag(controller, 1, 2);
    expect(band(controller.apply_frame(grabbed_b)) == "a c b d >2",
           "the grabbed b moves while it is active");
    // 帯の中ボタン: 掴んだ b（位置 2）を閉じると、右隣の d が位置 2 に入ってアクティブになる。
    expect(band(controller.apply_frame(CloseTab{2})) == "a c d >2",
           "closing the grabbed tab puts its right neighbor in its place");
    const DragTab stale{grabbed_b.tab, 1};
    expect(band(controller.apply_frame(stale)) == "a c d >2" &&
               band(controller.apply_frame(DragTab{grabbed_b.tab, 0})) == "a c d >2",
           "a drag of the closed tab does not move the neighbor that took its place");
    // Ctrl+W: アクティブなタブ（掴んだ c）を閉じる。
    applied(controller, SwitchTab{1});
    const DragTab grabbed_c = drag(controller, 1, 0);
    applied(controller, CloseTab{controller.active_tab()});
    const auto after = controller.frame();
    expect(band(controller.apply_frame(DragTab{grabbed_c.tab, 0})) == band(after),
           "after Ctrl+W closes the grabbed tab, its drag (and Esc back) moves nothing");
}

// 並べ替えはまだ読んでいないタブを読まず、一覧は帯の順で書く（決定 4）。
void verify_drag_unloaded()
{
    using nenenib::application::Session;
    using nenenib::application::SessionTab;
    using nenenib::core::Column;
    using nenenib::core::LineNumber;
    using nenenib::core::TextPosition;
    Editing editing(
        SessionReading{std::optional<Session>{Session{
            {SessionTab{drag_path("a"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 1},
             SessionTab{drag_path("b"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 0},
             SessionTab{drag_path("c"), TextPosition{LineNumber{1}, Column{1}}, LineNumber{1}, 2}},
            1}}},
        hold_four);
    EditorController &controller = editing.controller();
    const auto moved = controller.apply_frame(drag(controller, 1, 2));
    expect(band(moved) == "a c b >2" && editing.files().reads() == 1,
           "dragging between unloaded tabs reads nothing");
    applied(controller,
            nenenib::application::EndSession{nenenib::application::SessionEnd::window_closed});
    const auto &written = editing.session().written();
    expect(written.has_value() && written.value().tabs.size() == 3 &&
               written.value().tabs.at(1).path.file_name() == "c.txt" &&
               written.value().tabs.at(2).path.file_name() == "b.txt" &&
               written.value().active == 2,
           "the session list is written in the dragged band order");
}

// Vim のモードでも同じに動き、回数の待ち・録画・undo を動かさない（決定 5）。
void verify_drag_keeps_vim()
{
    Editing editing;
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    applied(controller, nenenib::application::InsertText{"alpha"});
    applied(controller, nenenib::application::NewTab{});
    applied(controller, nenenib::application::InsertText{"bravo"});
    applied(controller, nenenib::application::SelectEditMode{nenenib::core::EditMode::vim});
    applied(controller, SwitchTab{0});
    vim_replay(controller, "0qax2");
    const auto moved = controller.apply_frame(drag(controller, 0, 1));
    expect(moved.active_tab == 1 && vim_body(moved) == "lpha" &&
               controller.vim_state().count.has_value() &&
               controller.vim_state().macro_recording.has_value(),
           "a drag in Vim keeps the pending count and the recording");
    vim_replay(controller, "xq");
    expect(vim_body(controller.frame()) == "ha", "the count typed before the drag still applies");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "lpha", "undo after the drag undoes the last change");
    vim_replay(controller, "u");
    expect(vim_body(controller.frame()) == "alpha", "and the change before the drag");
}

// 帯の幅があれば、あふれた帯で動かしたタブは見える所へ送られる（決定 3）。
void verify_drag_reveals_tab()
{
    Editing editing;
    EditorController &controller = editing.controller();
    applied(controller, VisibleLines{10});
    for (std::size_t added = 0; added < 8; ++added)
    {
        applied(controller, nenenib::application::NewTab{});
    }
    applied(controller, nenenib::application::TitleBarWidth{1200});
    applied(controller, SwitchTab{0});
    expect(controller.frame().tab_scroll == 0, "the first tab is in view");
    expect(controller.apply_frame(drag(controller, 0, 8)).tab_scroll == 150,
           "a tab dragged to the hidden end scrolls the band to show it");
}
} // namespace

void verify_tab_drag_contracts()
{
    verify_destination();
    verify_drag_moves_active_tab();
    verify_drag_after_close();
    verify_drag_unloaded();
    verify_drag_keeps_vim();
    verify_drag_reveals_tab();
}
} // namespace nenenib::tests
