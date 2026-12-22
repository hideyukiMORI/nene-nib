// #2370 の 2 本目: 普通の最初の frame に出ない面の書式は、その面を最初に描く frame で箱の口
// panel_formats_ready が作る（ADR 0132 の 2026-12-22 の追補）。面ごとに 1 回だけ作り、作るたびに
// panel_formats_started と面の節目を 1 組打つ。作ってあれば何も作らず何も打たない。捨てた群は次に
// 描く frame で作り直す。作れなければ群を捨てて偽（renderer が描画の失敗の道へ返す）。
// 本物の DirectWrite の factory を使い、窓と device は作らない（ADR 0077）。替え玉の TimingPort に
// 打たれた順を数える（時計は読まない）。
#include "DirectWriteFactory.hpp"
#include "DisplayLanguage.hpp"
#include "Milestone.hpp"
#include "PanelFormat.hpp"
#include "PanelTextFormats.hpp"
#include "TextFormatBox.hpp"
#include "TimingPort.hpp"
#include "WindowChecks.hpp"

#include <dwrite_3.h>
#include <optional>
#include <vector>
#include <wrl/client.h>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
namespace win32 = nenenib::ui::win32;

class PanelMarks final : public app::TimingPort
{
  public:
    void mark(core::Milestone milestone) noexcept override
    {
        marks_.push_back(milestone);
    }

    [[nodiscard]] const std::vector<core::Milestone> &marks() const noexcept
    {
        return marks_;
    }

  private:
    std::vector<core::Milestone> marks_;
};

// 起動の書式を作り終えた箱の見立て（96 DPI・日本語・本文は既定の字体）。面の書式は持たない。
[[nodiscard]] std::optional<win32::TextFormatBox> started_box()
{
    const auto shared = directwrite_factory();
    win32::TextFormatBox box;
    if (!shared || FAILED(shared.As(&box.factory)))
    {
        return std::nullopt;
    }
    box.dpi = 96;
    box.language = core::DisplayLanguage::japanese;
    box.whole = true;
    return box;
}

[[nodiscard]] win32::PanelsDrawn drawn_of(std::initializer_list<win32::PanelFormat> panels)
{
    win32::PanelsDrawn drawn{};
    for (const auto panel : panels)
    {
        drawn.at(win32::panel_slot(panel)) = true;
    }
    return drawn;
}

void verify_made_once(win32::TextFormatBox box)
{
    PanelMarks timing;
    const auto drawn = drawn_of({win32::PanelFormat::project_search, win32::PanelFormat::tips});
    expect(win32::panel_formats_ready(box, drawn, 96, timing),
           "the panels a frame draws get their formats");
    const std::vector<core::Milestone> first{
        core::Milestone::panel_formats_started, core::Milestone::project_search_formats_created,
        core::Milestone::panel_formats_started, core::Milestone::tip_formats_created};
    expect(timing.marks() == first, "each panel made marks one started and one created mark");
    expect(win32::panel_formats_made(box, win32::PanelFormat::project_search) &&
               box.hit_place != nullptr && box.palette_progress != nullptr &&
               box.tab_tip != nullptr,
           "every format of the drawn groups is made");
    expect(!win32::panel_formats_made(box, win32::PanelFormat::preview) &&
               !win32::panel_formats_made(box, win32::PanelFormat::zen) &&
               !win32::panel_formats_made(box, win32::PanelFormat::tree),
           "the panels the frame does not draw stay without formats");
    const auto *line = box.hit_line.Get();
    const auto *tip = box.tab_tip.Get();
    expect(win32::panel_formats_ready(box, drawn, 96, timing),
           "the next frame with the same panels is ready");
    expect(timing.marks() == first, "a panel's formats are made only once (no more marks)");
    expect(box.hit_line.Get() == line && box.tab_tip.Get() == tip,
           "the next frame keeps the same formats (the layout memos stay keyed)");
}

void verify_every_panel(win32::TextFormatBox box)
{
    PanelMarks timing;
    win32::PanelsDrawn every{};
    every.fill(true);
    expect(win32::panel_formats_ready(box, every, 144, timing), "every panel can make its formats");
    for (const auto panel : win32::every_panel_format)
    {
        expect(win32::panel_formats_made(box, panel), "each panel group is made");
    }
    expect(box.preview_number != nullptr && box.preview_name != nullptr &&
               box.preview_note != nullptr,
           "the preview group makes its four formats");
    expect(timing.marks().size() == 2 * win32::every_panel_format.size(),
           "each of the panels marks once");
    const auto size = box.zen_line->GetFontSize();
    expect(size > 17.0F && size < 17.5F,
           "the panel formats are scaled by the DPI (11.5 DIP at 144)");
}

void verify_forgotten_is_remade(win32::TextFormatBox box)
{
    PanelMarks timing;
    const auto drawn = drawn_of({win32::PanelFormat::zen});
    static_cast<void>(win32::panel_formats_ready(box, drawn, 96, timing));
    win32::forget_panel_formats(box, win32::PanelFormat::zen);
    expect(!win32::panel_formats_made(box, win32::PanelFormat::zen),
           "a forgotten group is not made");
    expect(win32::panel_formats_ready(box, drawn, 96, timing) &&
               win32::panel_formats_made(box, win32::PanelFormat::zen),
           "the next frame drawing the panel makes it again");
    expect(timing.marks().size() == 4, "the remade group marks once more");
}

// 群を作り終えた後に捨てると、群の書式が 1 つも残らない（作る途中で落ちた群は同じ forget で捨てる
// ので、2 つ目以降の書式で落ちても群の全部が消える）。本物の DirectWrite
// では群の途中だけを落とせない ので、作りかけを捨てる 1
// 本（forget_panel_formats）が群の全部の書式に届く事をここで縛る。
void verify_forget_reaches_every_format(win32::TextFormatBox box)
{
    PanelMarks timing;
    win32::PanelsDrawn every{};
    every.fill(true);
    static_cast<void>(win32::panel_formats_ready(box, every, 96, timing));
    for (const auto panel : win32::every_panel_format)
    {
        win32::forget_panel_formats(box, panel);
    }
    expect(box.hit_line == nullptr && box.hit_place == nullptr && box.palette_progress == nullptr,
           "forgetting the project search group drops all three formats");
    expect(box.preview_line == nullptr && box.preview_number == nullptr &&
               box.preview_name == nullptr && box.preview_note == nullptr,
           "forgetting the preview group drops all four formats");
    expect(box.tab_tip == nullptr && box.zen_line == nullptr && box.explorer_strong == nullptr,
           "forgetting the one-format groups drops them");
}

// 描く側の入口の守り（panels_drawn と組）。作っていない群は描かずに返し、当たった回数を箱が数える。
void verify_drawable_guard(win32::TextFormatBox box)
{
    expect(!win32::panel_formats_drawable(box, win32::PanelFormat::preview) &&
               box.missed_panels == 1,
           "an entry reaching a panel whose formats were not made is turned back and counted");
    PanelMarks timing;
    static_cast<void>(
        win32::panel_formats_ready(box, drawn_of({win32::PanelFormat::preview}), 96, timing));
    expect(win32::panel_formats_drawable(box, win32::PanelFormat::preview) &&
               box.missed_panels == 1,
           "an entry reaching a made panel draws and is not counted");
}

void verify_failure_leaves_nothing()
{
    win32::TextFormatBox box;
    PanelMarks timing;
    expect(!win32::panel_formats_ready(box, drawn_of({win32::PanelFormat::tree}), 96, timing),
           "a box that cannot make the formats reports the failure");
    expect(!win32::panel_formats_made(box, win32::PanelFormat::tree),
           "a failed group is left without formats (the next frame tries again)");
    expect(timing.marks() == std::vector<core::Milestone>{core::Milestone::panel_formats_started},
           "a failed group marks only the start");
}
} // namespace

void verify_panel_formats()
{
    const auto box = started_box();
    if (!box.has_value())
    {
        unmeasured("panel text formats (no DirectWrite factory)");
        return;
    }
    verify_made_once(box.value());
    verify_every_panel(box.value());
    verify_forgotten_is_remade(box.value());
    verify_forget_reaches_every_format(box.value());
    verify_drawable_guard(box.value());
    verify_failure_leaves_nothing();
}
} // namespace nenenib::tests::ui
