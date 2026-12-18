// #1833（ADR 0169 の決定 4・ADR 0190 の決定 5）: 補完の面の画素。WIC の bitmap（SoftwareTarget）に
// CompletionPainter で描き、面の地が panel・選んだ行に current_line の面と text の枠（#1929）が
// 敷かれて左右 4 DIP は地のまま・出どころの印と名前が行の左に、補足が行の右端にあってその間に墨が
// 無い・面の外に何も描かない（影なし）・行の文字組みの保持が描き直しで増えないことを、ダークとライトで確かめる。配置は製品と
// 同じ core::completion_face_layout。窓・device は作らない。字の画素は字体に依るので、Segoe UI と
// Consolas が無い機械では測らない（QLT-013）。#2337 の種類の欄・当たった字・説明の欄の高さも同じ
// bitmap で測る。
#include "Appearance.hpp"
#include "BuiltinThemes.hpp"
#include "CompletionFace.hpp"
#include "CompletionFaceLayout.hpp"
#include "CompletionFaceRequest.hpp"
#include "CompletionKind.hpp"
#include "CompletionLayouts.hpp"
#include "CompletionNote.hpp"
#include "CompletionNoteText.hpp"
#include "CompletionPainter.hpp"
#include "CompletionPointer.hpp"
#include "CompletionRowView.hpp"
#include "CompletionSource.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "ContextMenuText.hpp"
#include "DevicePixels.hpp"
#include "DirectWriteFactory.hpp"
#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "IndentShift.hpp"
#include "IndentShiftKey.hpp"
#include "LayoutRect.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OperationBindings.hpp"
#include "OperationShortcut.hpp"
#include "Palette.hpp"
#include "PaletteRowKey.hpp"
#include "PaletteRowLayouts.hpp"
#include "PaletteTextRole.hpp"
#include "PointerClicks.hpp"
#include "SoftwareTarget.hpp"
#include "SyntaxPalette.hpp"
#include "Theme.hpp"
#include "VimSpecialKey.hpp"
#include "VimSpecialKeys.hpp"
#include "WindowChecks.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using nenenib::ui::win32::CompletionLayouts;
using nenenib::ui::win32::CompletionPainter;
using nenenib::ui::win32::ContextMenuText;
using nenenib::ui::win32::PaletteRowLayouts;
using Format = Microsoft::WRL::ComPtr<IDWriteTextFormat>;
using Pixels = SoftwareTarget::Pixels;

constexpr std::uint32_t dpi = 96;
constexpr std::size_t channels = 4;
constexpr std::int32_t face_left = 40;
// キャレットは bitmap の上の外に置き、面の最初の 3 行が bitmap（高さ 80）に写る。
constexpr core::LayoutRect caret{face_left, -20, face_left + 2, -2};
constexpr core::LayoutRect bounds{0, -1000, 1300, 1000};
// 種類の欄の幅（製品は renderer が書式で測る・ここでは Consolas 12 の `const` より広い固定の値）。
// 測った幅の道は verify_kinds_and_hits が CompletionPainter::kind_width で確かめる。
constexpr std::int32_t kind_width = 36;

[[nodiscard]] Format format_of(IDWriteFactory2 &factory, const wchar_t *family, float size)
{
    Format format;
    if (FAILED(factory.CreateTextFormat(family, nullptr, DWRITE_FONT_WEIGHT_NORMAL,
                                        DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size,
                                        L"", format.GetAddressOf())))
    {
        return nullptr;
    }
    format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return format;
}

[[nodiscard]] std::size_t index_of(std::int32_t x, std::int32_t y) noexcept
{
    return ((static_cast<std::size_t>(y) * SoftwareTarget::width) + static_cast<std::size_t>(x)) *
           channels;
}

[[nodiscard]] bool pixel_is(const Pixels &pixels, std::int32_t x, std::int32_t y,
                            core::RgbColor color)
{
    const auto at = index_of(x, y);
    return pixels.size() > at + 3 && pixels.at(at) == color.blue &&
           pixels.at(at + 1) == color.green && pixels.at(at + 2) == color.red;
}

// 矩形の中で color と違う画素の数（墨の量）。
[[nodiscard]] std::size_t inked(const Pixels &pixels, const core::LayoutRect &area,
                                core::RgbColor color)
{
    std::size_t count = 0;
    for (auto y = std::max(area.top, 0); y < std::min(area.bottom, 80); ++y)
    {
        for (auto x = area.left; x < area.right; ++x)
        {
            count += pixel_is(pixels, x, y, color) ? 0U : 1U;
        }
    }
    return count;
}

[[nodiscard]] app::CompletionView sample_view(std::size_t selected)
{
    return app::CompletionView{
        7,
        {app::CompletionRowView{"main",
                                "int ()",
                                core::CompletionSource::language_server,
                                core::CompletionKind::function,
                                {}},
         app::CompletionRowView{
             "max", "", core::CompletionSource::buffer, core::CompletionKind::word, {}},
         app::CompletionRowView{
             "mix", "", core::CompletionSource::other_buffers, core::CompletionKind::word, {}}},
        selected,
        0,
        3,
        true,
        core::Column{1},
        nullptr};
}

[[nodiscard]] core::CompletionFaceLayout layout_of(const app::CompletionView &view)
{
    return core::completion_face_layout(core::CompletionFaceRequest{
        caret, face_left, bounds, view.rows.size(), view.selected, view.detailed, dpi, kind_width});
}

void verify_face(SoftwareTarget &target, const ContextMenuText &text, const core::Palette &palette)
{
    const core::SyntaxPalette body = core::ubuntu_aubergine_body;
    CompletionLayouts layouts;
    const auto paint = [&](const app::CompletionView &view)
    {
        return target.painted(
            [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
            {
                CompletionPainter painter(surface, *brush, text, layouts);
                painter.paint(view, layout_of(view), palette, body);
            });
    };
    const auto view = sample_view(1);
    const auto layout = layout_of(view);
    const auto pixels = paint(view);
    const auto first = core::completion_face_row(layout, 0);
    const auto second = core::completion_face_row(layout, 1);
    expect(!layout.above && layout.rows == 3 && first.top >= 0 && second.bottom <= 80 &&
               pixel_is(pixels, first.left + 6, first.top + 2, palette.panel),
           "the completion face is filled with the panel color under the caret");
    expect(pixel_is(pixels, second.left + 8, second.top + 2, palette.current_line) &&
               pixel_is(pixels, second.left + 2, second.top + 2, palette.panel) &&
               pixel_is(pixels, first.left + 8, first.top + 2, palette.panel),
           "the chosen row lays the current line face 4 DIP inside the row");
    // #1929: 選んだ行は text の 1 DIP の枠で囲む（current_line と panel の差は色では見えない）。
    expect(pixel_is(pixels, second.left + 20, second.top, palette.text) &&
               !pixel_is(pixels, first.left + 20, first.top, palette.text),
           "the chosen row has a text frame and the other rows have none");
    const auto mark = core::completion_face_mark(layout, 0);
    const auto label = core::completion_face_label(layout, 0);
    const auto detail = core::completion_face_detail(layout, 0);
    const core::LayoutRect name{label.left, label.top, label.left + 40, label.bottom};
    const core::LayoutRect gap{label.left + 60, label.top, detail.right - 60, label.bottom};
    const core::LayoutRect note{detail.right - 50, detail.top, detail.right, detail.bottom};
    expect(inked(pixels, mark, palette.panel) > 0 && inked(pixels, name, palette.panel) > 0,
           "a row draws the kind word and the candidate name on the left");
    expect(inked(pixels, note, palette.panel) > 0 && inked(pixels, gap, palette.panel) == 0,
           "the detail sits at the right end with nothing between it and the name");
    const auto plain = core::completion_face_detail(layout, 2);
    expect(inked(pixels, core::LayoutRect{plain.right - 50, plain.top, plain.right, plain.bottom},
                 palette.panel) == 0,
           "a row without a detail draws nothing in the detail column");
    expect(pixel_is(pixels, layout.panel.left - 2, first.top + 2, core::RgbColor{0, 0, 0}) &&
               pixel_is(pixels, layout.panel.right + 2, first.top + 2, core::RgbColor{0, 0, 0}),
           "nothing is drawn outside the face (no shadow)");
    const auto held = layouts.size();
    static_cast<void>(paint(view));
    expect(held > 0 && layouts.size() == held, "drawing the same face again makes no new layouts");
}

// #2267: 欄に入り切らない補足は後ろを「…」で切り、頭を残す（右寄せの字組みを左の縁で切らない）。
// 描いた文字組みを保持から引いて、字の頭が欄の左の縁より右・幅が欄の中に在る事を測る。
void verify_long_detail(SoftwareTarget &target, const ContextMenuText &text,
                        const core::Palette &palette)
{
    const core::SyntaxPalette body = core::ubuntu_aubergine_body;
    CompletionLayouts layouts;
    const std::string detail = "func(format string, a ...any) string";
    const app::CompletionView view{9,
                                   {app::CompletionRowView{"Sprintf",
                                                           detail,
                                                           core::CompletionSource::language_server,
                                                           core::CompletionKind::function,
                                                           {}}},
                                   0,
                                   0,
                                   1,
                                   true,
                                   core::Column{1},
                                   nullptr};
    const auto layout = layout_of(view);
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            CompletionPainter painter(surface, *brush, text, layouts);
            painter.paint(view, layout, palette, body);
        }));
    const auto area = core::completion_face_detail(layout, 0);
    const auto drawn = layouts.rows().obtain(
        nenenib::ui::win32::PaletteRowKey{text.key, nenenib::ui::win32::PaletteTextRole::trailing,
                                          detail, area, dpi},
        [] { return PaletteRowLayouts::TextLayout{}; });
    DWRITE_TEXT_METRICS metrics{};
    FLOAT head_x = -1.0F;
    FLOAT head_y = 0.0F;
    DWRITE_HIT_TEST_METRICS head{};
    expect(drawn != nullptr && SUCCEEDED(drawn->GetMetrics(&metrics)) &&
               SUCCEEDED(drawn->HitTestTextPosition(0, FALSE, &head_x, &head_y, &head)),
           "the long detail was laid out and kept");
    Microsoft::WRL::ComPtr<IDWriteTextLayout> whole;
    const std::wstring wide = L"func(format string, a ...any) string";
    DWRITE_TEXT_METRICS full{};
    expect(SUCCEEDED(text.dwrite->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                                   text.key, 10000.0F, 100.0F,
                                                   whole.GetAddressOf())) &&
               SUCCEEDED(whole->GetMetrics(&full)) &&
               full.width > static_cast<FLOAT>(core::width_of(area)),
           "the sample detail is wider than the detail column");
    expect(metrics.left >= 0.0F && head_x >= 0.0F &&
               metrics.width <= static_cast<FLOAT>(core::width_of(area)) + 0.5F,
           "a detail wider than its column keeps its head inside the column (cut at the end with "
           "an ellipsis, no piece of a character at the left edge)");
}

// 矩形の中で color に近い（各色の差が tolerance 以内の）画素の数。
[[nodiscard]] std::size_t tinted(const Pixels &pixels, const core::LayoutRect &area,
                                 core::RgbColor color, int tolerance)
{
    const auto within = [tolerance](std::uint8_t left, std::uint8_t right)
    { return std::abs(static_cast<int>(left) - static_cast<int>(right)) <= tolerance; };
    std::size_t count = 0;
    for (auto y = std::max(area.top, 0); y < std::min(area.bottom, 80); ++y)
    {
        for (auto x = std::max(area.left, 0);
             x < std::min(area.right, static_cast<std::int32_t>(SoftwareTarget::width)); ++x)
        {
            const auto at = index_of(x, y);
            count += within(pixels.at(at), color.blue) && within(pixels.at(at + 1), color.green) &&
                             within(pixels.at(at + 2), color.red)
                         ? 1U
                         : 0U;
        }
    }
    return count;
}

// #2337: 行の頭の種類の短い単語は構文の色、名前の当たった字は accent で、当たっていない字は text。
// 当たった字の色は文字組みに置いた brush で、字を描き重ねない。
void verify_kinds_and_hits(SoftwareTarget &target, const ContextMenuText &text,
                           const core::Theme &theme)
{
    const core::Palette &palette = theme.ui;
    const core::SyntaxPalette body = theme.body;
    CompletionLayouts layouts;
    const app::CompletionView view{
        11,
        {app::CompletionRowView{"get_user_status",
                                "fn(u32) -> Status",
                                core::CompletionSource::language_server,
                                core::CompletionKind::function,
                                {core::OffsetRange{core::Offset{0}, core::Offset{3}}}},
         app::CompletionRowView{"gusher",
                                "",
                                core::CompletionSource::user_snippet,
                                core::CompletionKind::snippet,
                                {}}},
        1,
        0,
        2,
        true,
        core::Column{1},
        nullptr};
    core::CompletionFaceLayout layout{};
    const auto pixels = target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            static_cast<void>(layouts.prepare(surface, theme, core::DisplayLanguage::english));
            CompletionPainter painter(surface, *brush, text, layouts);
            layout = core::completion_face_layout(core::CompletionFaceRequest{
                caret, face_left, bounds, view.rows.size(), view.selected, view.detailed, dpi,
                painter.kind_width()});
            painter.paint(view, layout, palette, body);
        });
    expect(tinted(pixels, core::completion_face_mark(layout, 0), body.function, 48) > 0 &&
               tinted(pixels, core::completion_face_mark(layout, 1), body.string, 48) > 0 &&
               tinted(pixels, core::completion_face_mark(layout, 0), body.string, 16) == 0,
           "the kind word takes the syntax color of its kind");
    const auto mark = core::completion_face_mark(layout, 0);
    const auto label = core::completion_face_label(layout, 0);
    expect(layout.kind_width > 0 && label.left - mark.right == core::to_pixels(8, dpi) &&
               inked(pixels, core::LayoutRect{mark.right, mark.top, label.left, mark.bottom},
                     palette.panel) == 0,
           "the kind column is as wide as its widest word and 8 DIP of space part it from the "
           "label");
    const core::LayoutRect head{label.left, label.top, label.left + 18, label.bottom};
    const core::LayoutRect tail{label.left + 40, label.top, label.right - 120, label.bottom};
    expect(tinted(pixels, head, palette.accent, 48) > 0 &&
               tinted(pixels, tail, palette.accent, 48) == 0 &&
               tinted(pixels, tail, palette.text, 48) > 0,
           "the letters the query hit are drawn in the accent color and the rest in text");
}

[[nodiscard]] app::CompletionView note_view(std::size_t rows,
                                            std::shared_ptr<const core::CompletionNoteText> note)
{
    app::CompletionView view{13, {}, 0, 0, rows, true, core::Column{1}, std::move(note)};
    for (std::size_t row = 0; row < rows; ++row)
    {
        view.rows.push_back(app::CompletionRowView{"get_user_status",
                                                   "fn(u32) -> Status",
                                                   core::CompletionSource::language_server,
                                                   core::CompletionKind::function,
                                                   {}});
    }
    return view;
}

// 説明の欄を描いた画素と欄の矩形と面の配置。
using NotePaint = std::pair<Pixels, std::pair<core::LayoutRect, core::CompletionFaceLayout>>;

[[nodiscard]] NotePaint paint_note(SoftwareTarget &target, const ContextMenuText &text,
                                   const core::Theme &theme, const app::CompletionView &view)
{
    CompletionLayouts layouts;
    const auto layout = layout_of(view);
    core::LayoutRect panel{};
    auto pixels = target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            static_cast<void>(layouts.prepare(surface, theme, core::DisplayLanguage::english));
            CompletionPainter painter(surface, *brush, text, layouts);
            painter.paint(view, layout, theme.ui, theme.body);
            const auto note = core::completion_note_layout(layout, bounds);
            if (note.has_value() && view.note != nullptr)
            {
                panel = painter.paint_note(view.note, note.value(), theme.ui);
            }
        });
    return NotePaint{std::move(pixels), {panel, layout}};
}

// 8 行の面の横の短い説明の欄は、面の高さに伸びず中身の高さに縮む。
void verify_note_shrinks(SoftwareTarget &target, const ContextMenuText &text,
                         const core::Theme &theme)
{
    const auto note = std::make_shared<const core::CompletionNoteText>(
        core::CompletionNoteText{"fn(u32) -> Status", {}, "Returns the status.", {}, ""});
    const auto [pixels, placed] = paint_note(target, text, theme, note_view(8, note));
    const auto &[panel, layout] = placed;
    expect(layout.rows == 8 && panel.left == layout.panel.right + core::completion_note_gap_dips &&
               panel.top == layout.panel.top && panel.bottom < layout.panel.bottom &&
               pixel_is(pixels, panel.left + 12, panel.top + 2, theme.ui.panel),
           "the note sits right of the face on the panel color and shrinks to its content");
    const auto inner = core::completion_note_inner(panel, dpi);
    expect(inked(pixels, inner, theme.ui.panel) > 0 &&
               inked(pixels,
                     core::LayoutRect{panel.right + 2, panel.top, panel.right + 40, panel.bottom},
                     core::RgbColor{0, 0, 0}) == 0,
           "the note draws its text inside and nothing beyond its right edge");
}

// 長い説明の欄は上限 240 DIP で止まり、説明の文は行の境目で切って最後の見える行の終わりを「…」に
// する（文字組みの高さを見える行までにして省略の印を置く）。
void verify_note_cut(SoftwareTarget &target, const ContextMenuText &text, const core::Theme &theme)
{
    std::string long_text;
    for (int line = 0; line < 40; ++line)
    {
        long_text += "Returns the current status for the user number and logs nothing. ";
    }
    const auto view =
        note_view(8, std::make_shared<const core::CompletionNoteText>(
                         core::CompletionNoteText{"fn(u32) -> Status", {}, long_text, {}, ""}));
    CompletionLayouts layouts;
    const auto layout = layout_of(view);
    const auto area = core::completion_note_layout(layout, bounds);
    core::LayoutRect panel{};
    static_cast<void>(target.painted(
        [&](ID2D1RenderTarget &surface, ID2D1SolidColorBrush *brush)
        {
            static_cast<void>(layouts.prepare(surface, theme, core::DisplayLanguage::english));
            CompletionPainter painter(surface, *brush, text, layouts);
            if (area.has_value())
            {
                panel = painter.paint_note(view.note, area.value(), theme.ui);
            }
        }));
    const auto &kept = layouts.note();
    const auto doc = kept.has_value() ? std::get<3>(kept.value()).at(2).first : nullptr;
    DWRITE_TRIMMING trimming{};
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    DWRITE_TEXT_METRICS metrics{};
    // 行の境目で切るので、欄は上限から 1 行の高さ未満だけ低くなってよい。
    const auto cap = core::to_pixels(core::completion_note_height_dips, dpi);
    expect(core::height_of(panel) <= cap &&
               core::height_of(panel) > cap - core::to_pixels(core::completion_note_line_dips, dpi),
           "a long note stops at 240 DIP");
    expect(doc != nullptr && SUCCEEDED(doc->GetTrimming(&trimming, sign.GetAddressOf())) &&
               sign != nullptr && SUCCEEDED(doc->GetMetrics(&metrics)) &&
               doc->GetMaxHeight() <= static_cast<float>(core::height_of(panel)) &&
               metrics.lineCount > 1,
           "a long note stops at 240 DIP and its text ends with an ellipsis on the last line "
           "that fits");
}

// 2 行の面の横の説明の欄は面の高さで切られず、面より下まで説明の文が読める。
void verify_note_outgrows_face(SoftwareTarget &target, const ContextMenuText &text,
                               const core::Theme &theme)
{
    const auto note = std::make_shared<const core::CompletionNoteText>(core::CompletionNoteText{
        "fn(u32) -> Status",
        {},
        "Returns the current status for the user number. Returns Unknown when the number is "
        "not found. Logs nothing and never blocks.",
        {},
        ""});
    const auto [pixels, placed] = paint_note(target, text, theme, note_view(2, note));
    const auto &[panel, layout] = placed;
    const auto inner = core::completion_note_inner(panel, dpi);
    expect(layout.rows == 2 && panel.top == layout.panel.top &&
               panel.bottom > layout.panel.bottom + core::completion_note_line_dips &&
               inked(pixels, core::LayoutRect{inner.left, layout.panel.bottom + 4, inner.right, 80},
                     theme.ui.panel) > 0,
           "beside a face of two rows the note keeps its own height and its text shows below the "
           "face");
}

// #1845（ADR 0169 の決定 3）: Vim の INSERT の補完の鍵の振り分け。Ctrl+N は INSERT で常に engine の
// Ctrl-n、Ctrl+P・Ctrl+E は補完の面が開いている間だけ engine の鍵で、閉じていれば今までの道
// （Ctrl+P はファイルの一覧）へ流す。Ctrl+Y は面が無くても engine の Ctrl-y（Emmet の `Ctrl+Y ,`・
// #2321 の段 2c）。INSERT の外・Ctrl 以外の修飾つき・ほかの鍵は写さない。
void verify_vim_completion_keys()
{
    using nenenib::core::VimSpecialKey;
    using nenenib::ui::win32::vim_completion_key;
    expect(vim_completion_key('N', true, true, false) == VimSpecialKey::control_n &&
               vim_completion_key('N', true, true, true) == VimSpecialKey::control_n,
           "Ctrl+N is the engine key Ctrl-n in the Vim INSERT mode, face open or closed");
    expect(!vim_completion_key('P', true, true, false).has_value() &&
               !vim_completion_key('E', true, true, false).has_value(),
           "with no face shown (closed, or only waiting for the server) Ctrl+P goes on to the file "
           "list and Ctrl+E stays as it was");
    expect(vim_completion_key('Y', true, true, false) == VimSpecialKey::control_y &&
               !vim_completion_key('Y', true, false, false).has_value() &&
               !vim_completion_key('Y', false, true, false).has_value(),
           "Ctrl+Y is the engine key Ctrl-y in the Vim INSERT mode even with no face shown (the "
           "Emmet leader), and only there");
    expect(vim_completion_key('P', true, true, true) == VimSpecialKey::control_p &&
               vim_completion_key('E', true, true, true) == VimSpecialKey::control_e &&
               vim_completion_key('Y', true, true, true) == VimSpecialKey::control_y,
           "with the face open Ctrl+P is the previous candidate and Ctrl+E / Ctrl+Y end the "
           "completion");
    expect(!vim_completion_key('N', true, false, true).has_value() &&
               !vim_completion_key('P', true, false, true).has_value(),
           "outside the Vim INSERT mode no completion key is sent");
    expect(!vim_completion_key('N', false, true, true).has_value() &&
               !vim_completion_key('Q', true, true, true).has_value(),
           "a key without Ctrl alone, and a key that is not a completion key, are not sent");
    // INSERT の字下げの Ctrl+T（#2194）は INSERT の間だけ engine へ送り、ほかではタブの鍵へ流す。
    using nenenib::ui::win32::vim_insert_key;
    expect(vim_insert_key('T', true, true) == VimSpecialKey::control_t &&
               !vim_insert_key('T', true, false).has_value() &&
               !vim_insert_key('T', false, true).has_value() &&
               !vim_insert_key('D', true, true).has_value(),
           "Ctrl+T goes to the engine only in the Vim INSERT mode");
    using nenenib::application::CompletionStep;
    using nenenib::ui::win32::vim_completion_step_for;
    expect(vim_completion_step_for(VK_DOWN, false) == CompletionStep::next &&
               vim_completion_step_for(VK_UP, false) == CompletionStep::previous &&
               vim_completion_step_for(VK_NEXT, false) == CompletionStep::page_next &&
               vim_completion_step_for(VK_PRIOR, false) == CompletionStep::page_previous,
           "Down, Up, PageDown and PageUp choose the rows of a Vim completion face (#2024)");
    expect(!vim_completion_step_for(VK_DOWN, true).has_value() &&
               !vim_completion_step_for(VK_LEFT, false).has_value() &&
               !vim_completion_step_for(VK_HOME, false).has_value(),
           "Shift with an arrow, and the other keys, stay Vim keys");
    using nenenib::ui::win32::tab_closes_completion;
    expect(tab_closes_completion(true, true) && !tab_closes_completion(false, true) &&
               !tab_closes_completion(true, false),
           "Shift+Tab closes an open completion face before the tab character (#1971), a plain "
           "Tab goes to the face, and with no face nothing is sent first");
}

// 補完の 2 つ目の鍵（施主決定 D104）: 通常モードの Ctrl+I は操作「補完」で、Vim のモードの
// Ctrl+I は今までどおり操作に当たらない。Ctrl+I の WM_CHAR（Tab・0x09）は Ctrl を押している間の
// 文字として type_character が捨てるので、本文に Tab は入らない。素の I・素の Tab・Shift+Tab は
// 操作の鍵にならない（今までの道）。
void verify_second_completion_key()
{
    using nenenib::core::EditMode;
    using nenenib::core::EditorOperation;
    using nenenib::core::operation_for;
    using nenenib::ui::win32::operation_chord;
    const auto chord = operation_chord('I', true, false);
    expect(chord.has_value() &&
               operation_for(chord.value(), EditMode::ordinary) == EditorOperation::complete,
           "Ctrl+I opens the completion in the ordinary mode");
    expect(chord.has_value() && !operation_for(chord.value(), EditMode::vim).has_value(),
           "Ctrl+I is not an operation in the Vim mode");
    const auto spaced = operation_chord(VK_SPACE, true, false);
    expect(spaced.has_value() &&
               operation_for(spaced.value(), EditMode::ordinary) == EditorOperation::complete,
           "Ctrl+Space still opens the completion");
    expect(!operation_chord('I', false, false).has_value() &&
               !operation_chord(VK_TAB, false, false).has_value() &&
               !operation_chord(VK_TAB, false, true).has_value(),
           "a plain I, Tab and Shift+Tab are not operation chords");
    // 素の Tab と Shift+Tab は通常モードの字下げの鍵で、向きは Tab が深く・Shift+Tab
    // が浅く（#2250）。
    using nenenib::ui::win32::tab_indent_shift;
    expect(tab_indent_shift(false) == nenenib::core::IndentShift::deeper &&
               tab_indent_shift(true) == nenenib::core::IndentShift::shallower,
           "Tab indents deeper and Shift+Tab shallower in the ordinary mode");
}

// #1844 の再確認 R1b・L1b・L3b: 面のマウスの守り。面の上で始まった押しの列の 2 回目・3 回目は本文へ
// 渡さない・窓の外へ出た / 捕まえが変わったら押した行の覚えを下ろす・面の上の右と中の押しは面が
// 受ける。
void verify_completion_pointer_guards()
{
    using nenenib::application::PointerClicks;
    using nenenib::ui::win32::completion_press_lost;
    using nenenib::ui::win32::completion_swallows_press;
    using nenenib::ui::win32::completion_takes_button;
    expect(completion_swallows_press(PointerClicks::double_, true) &&
               completion_swallows_press(PointerClicks::triple, true) &&
               !completion_swallows_press(PointerClicks::single, true) &&
               !completion_swallows_press(PointerClicks::double_, false),
           "the second and third press of a click that began on the face do not reach the text");
    expect(completion_press_lost(WM_MOUSELEAVE) && completion_press_lost(WM_CAPTURECHANGED) &&
               !completion_press_lost(WM_MOUSEMOVE) && !completion_press_lost(WM_LBUTTONUP),
           "leaving the window or losing the capture forgets the row pressed on the face");
    expect(completion_takes_button(true, true) && !completion_takes_button(true, false) &&
               !completion_takes_button(false, true),
           "a right or middle press on the visible face is taken by the face");
}
} // namespace

void verify_completion_paint()
{
    verify_completion_pointer_guards();
    verify_second_completion_key();
    verify_vim_completion_keys();
    verify_ghost_text_paint();
    SoftwareTarget target;
    const auto factory = directwrite_factory();
    if (!target.ready() || factory == nullptr)
    {
        unmeasured("the completion face needs WIC and DirectWrite");
        return;
    }
    if (!installed(*factory.Get(), L"Segoe UI") || !installed(*factory.Get(), L"Consolas"))
    {
        unmeasured("the completion face pixels need Segoe UI and Consolas");
        return;
    }
    const Format name = format_of(*factory.Get(), L"Segoe UI", 13.0F);
    const Format key = format_of(*factory.Get(), L"Consolas", 12.0F);
    if (name == nullptr || key == nullptr)
    {
        unmeasured("the completion face formats could not be made");
        return;
    }
    const ContextMenuText text{factory.Get(), name.Get(), key.Get(), dpi};
    for (const auto appearance : {core::Appearance::dark, core::Appearance::light})
    {
        verify_face(target, text, core::palette_for(appearance));
        verify_long_detail(target, text, core::palette_for(appearance));
    }
    for (const core::Theme &theme : {core::builtin_themes[0], core::builtin_themes[1]})
    {
        verify_kinds_and_hits(target, text, theme);
        verify_note_shrinks(target, text, theme);
        verify_note_outgrows_face(target, text, theme);
        verify_note_cut(target, text, theme);
    }
}
} // namespace nenenib::tests::ui
