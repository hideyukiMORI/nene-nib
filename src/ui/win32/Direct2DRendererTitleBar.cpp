// タブの帯（自前のタイトルバー・ADR 0056）とタブの札（#1789）の描画。Direct2DRenderer.cpp の
// 長さの上限（CNF-014）のため翻訳単位を分けた（同じクラス・振る舞いは変えない）。
#include "Direct2DRenderer.hpp"
#include "Direct2DRendererDetail.hpp"

#include "DiskState.hpp"
#include "DocumentView.hpp"
#include "EditorFrame.hpp"
#include "HoverTip.hpp"
#include "LayoutRect.hpp"
#include "LspSignature.hpp"
#include "PaletteRowKey.hpp"
#include "PaletteTextRole.hpp"
#include "PanelFormat.hpp"
#include "PanelTextFormats.hpp"
#include "RectCovers.hpp"
#include "RgbColor.hpp"
#include "TabDiskPaint.hpp"
#include "TabOutsideMark.hpp"
#include "TabTip.hpp"
#include "TabTipBox.hpp"
#include "TitleBarHit.hpp"
#include "TitleBarLayout.hpp"
#include "TitleBarTarget.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace nenenib::ui::win32
{
namespace
{
[[nodiscard]] D2D1_POINT_2F centre_of(const core::LayoutRect &area) noexcept
{
    return D2D1::Point2F(static_cast<float>(area.left + area.right) / 2.0F,
                         static_cast<float>(area.top + area.bottom) / 2.0F);
}
} // namespace

using detail::to_color;
using detail::to_rect;

void Direct2DRenderer::draw_cross(const core::LayoutRect &box, float half, float stroke)
{
    const auto centre = centre_of(box);
    context_->DrawLine(D2D1::Point2F(centre.x - half, centre.y - half),
                       D2D1::Point2F(centre.x + half, centre.y + half), brush_.Get(), stroke);
    context_->DrawLine(D2D1::Point2F(centre.x + half, centre.y - half),
                       D2D1::Point2F(centre.x - half, centre.y + half), brush_.Get(), stroke);
}

void Direct2DRenderer::draw_caption_glyphs(const core::TitleBarLayout &layout, core::RgbColor color)
{
    brush_->SetColor(to_color(color));
    const float stroke = scaled(1.0F);
    const float half = static_cast<float>(layout.glyph) / 2.0F;
    const auto minimize = centre_of(layout.minimize);
    context_->DrawLine(D2D1::Point2F(minimize.x - half, minimize.y),
                       D2D1::Point2F(minimize.x + half, minimize.y), brush_.Get(), stroke);
    const auto maximize = centre_of(layout.maximize);
    context_->DrawRectangle(
        D2D1::RectF(maximize.x - half, maximize.y - half, maximize.x + half, maximize.y + half),
        brush_.Get(), stroke);
    draw_cross(layout.close, half, stroke);
}

void Direct2DRenderer::draw_tab_face(const core::TitleBarLayout &layout,
                                     const core::LayoutRect &tab, core::RgbColor color)
{
    // 上の角だけ丸め、下は帯の下端と面一にする（docs/design/2026-09-15-look.md 第 2 節）。
    fill_rounded(tab, color, static_cast<float>(layout.corner_radius));
    fill(core::LayoutRect{tab.left, tab.bottom - layout.corner_radius, tab.right, tab.bottom},
         color);
}

void Direct2DRenderer::draw_button_face(const application::EditorFrame &frame,
                                        const core::TitleBarLayout &layout,
                                        const core::LayoutRect &box, core::TitleBarTarget target)
{
    // ×・「∨」・「＋」にマウスを載せているときだけ toggle の面（ADR 0056 の決定 12）。
    if (layout.hovered == target)
    {
        fill_rounded(box, frame.palette.toggle, static_cast<float>(layout.button_radius));
    }
}

void Direct2DRenderer::draw_tab(const application::EditorFrame &frame,
                                const core::TitleBarLayout &layout, std::size_t index)
{
    const auto tab = core::tab_rect(layout, index);
    const bool active = index == layout.active;
    const bool lit = active || core::tab_hovered(layout, index);
    if (active)
    {
        draw_tab_face(layout, tab, frame.palette.tab_active);
        fill(core::LayoutRect{tab.left, tab.bottom - layout.underline, tab.right, tab.bottom},
             frame.palette.accent);
    }
    if (!active && lit)
    {
        draw_tab_face(layout, tab, frame.palette.tab_hover);
    }
    // × はアクティブなタブとマウスを載せたタブにだけある（D21）。題名はその左端まで。
    const auto close = core::tab_close_rect(layout, index);
    const auto right = close.has_value() ? close.value().left : tab.right - layout.tab_padding;
    const core::LayoutRect title{tab.left + layout.tab_padding, tab.top, right, tab.bottom};
    // プレビューのタブの題名は斜体（ADR 0179 の決定
    // 10）。色は普通のタブと同じ。外で消えたファイルの
    // 題名は取り消し線、外でも変わっているタブは題名の前に印（ADR 0202 の決定 7）。
    const auto &view = frame.tabs.at(index);
    IDWriteTextFormat *const format =
        view.transient ? formats_.tab_transient.Get() : formats_.tab.Get();
    write_tab_title(view, format, draw_outside_mark(frame, view, format, title),
                    lit ? frame.palette.text : frame.palette.muted);
    if (!close.has_value())
    {
        return;
    }
    draw_button_face(frame, layout, close.value(),
                     core::TitleBarTarget{core::TitleBarHit::tab_close, index});
    brush_->SetColor(to_color(frame.palette.muted));
    draw_cross(close.value(), static_cast<float>(layout.glyph) / 2.0F, scaled(1.0F));
}

// 印は題名の欄の左端に本文のテーマの warning の色で描き（診断の波線と同じ出どころ・色のトークンは
// 足さない）、題名の欄を印の幅だけ右へ詰めて返す。diverged でなければ欄をそのまま返す。
core::LayoutRect Direct2DRenderer::draw_outside_mark(const application::EditorFrame &frame,
                                                     const application::DocumentView &view,
                                                     IDWriteTextFormat *format,
                                                     const core::LayoutRect &title)
{
    if (view.disk != application::DiskState::diverged)
    {
        return title;
    }
    const auto mark = tab_layouts_.obtain(
        PaletteRowKey{format, PaletteTextRole::plain, core::tab_outside_mark, title, dpi_},
        [&] { return text_layout(core::tab_outside_mark, format, title); });
    brush_->SetColor(to_color(frame.body.warning));
    const auto width = static_cast<std::int32_t>(
        paint_outside_mark(*context_.Get(), brush_.Get(), mark.Get(), to_rect(title)));
    return core::LayoutRect{std::min(title.left + width, title.right), title.top, title.right,
                            title.bottom};
}

void Direct2DRenderer::write_tab_title(const application::DocumentView &view,
                                       IDWriteTextFormat *format, const core::LayoutRect &title,
                                       core::RgbColor color)
{
    const std::string_view text = view.title.text();
    const bool struck = view.disk == application::DiskState::missing;
    // 題名の文字組みは帯の保持から引く（#924）。書式に焼いた文字単位の省略記号ごと保持し、
    // DrawTextW と同じ画素（tests/ui の GutterLayoutTests）。取り消し線の題名（外で消えたファイル・
    // ADR 0202 の決定 7）は保持の layout を書き換えないよう、その frame だけの layout を作る。
    const auto shown =
        struck
            ? struck_layout(text, format, title)
            : tab_layouts_.obtain(PaletteRowKey{format, PaletteTextRole::plain, text, title, dpi_},
                                  [&] { return text_layout(text, format, title); });
    if (!shown)
    {
        return;
    }
    brush_->SetColor(to_color(color));
    context_->PushAxisAlignedClip(to_rect(title), D2D1_ANTIALIAS_MODE_ALIASED);
    context_->DrawTextLayout(
        D2D1::Point2F(static_cast<float>(title.left), static_cast<float>(title.top)), shown.Get(),
        brush_.Get());
    context_->PopAxisAlignedClip();
}

Direct2DRenderer::TextLayout Direct2DRenderer::struck_layout(std::string_view text,
                                                             IDWriteTextFormat *format,
                                                             const core::LayoutRect &title)
{
    if (core::width_of(title) <= 0 || core::height_of(title) <= 0)
    {
        return nullptr;
    }
    auto made = text_layout(text, format, title);
    strike_title(made.Get());
    return made;
}

void Direct2DRenderer::draw_tabs(const application::EditorFrame &frame,
                                 const core::TitleBarLayout &layout)
{
    // タブの領域の外（左へ送られた分と「∨」の下）は描かない（D20）。
    context_->PushAxisAlignedClip(to_rect(layout.viewport), D2D1_ANTIALIAS_MODE_ALIASED);
    const std::size_t count = std::min(frame.tabs.size(), layout.tab_count);
    for (std::size_t index = 0; index < count; ++index)
    {
        if (core::tab_visible(layout, index))
        {
            draw_tab(frame, layout, index);
        }
    }
    context_->PopAxisAlignedClip();
}

void Direct2DRenderer::draw_add_tab(const application::EditorFrame &frame,
                                    const core::TitleBarLayout &layout)
{
    draw_button_face(frame, layout, layout.add_tab,
                     core::TitleBarTarget{core::TitleBarHit::add_tab, 0});
    brush_->SetColor(to_color(frame.palette.muted));
    const auto plus = centre_of(layout.add_tab);
    const float half = static_cast<float>(layout.glyph) / 2.0F;
    const float stroke = scaled(1.0F);
    context_->DrawLine(D2D1::Point2F(plus.x - half, plus.y), D2D1::Point2F(plus.x + half, plus.y),
                       brush_.Get(), stroke);
    context_->DrawLine(D2D1::Point2F(plus.x, plus.y - half), D2D1::Point2F(plus.x, plus.y + half),
                       brush_.Get(), stroke);
}

void Direct2DRenderer::draw_tab_list(const application::EditorFrame &frame,
                                     const core::TitleBarLayout &layout)
{
    // 「∨」はあふれているときだけある（D20）。押したときの一覧は #240。
    draw_button_face(frame, layout, layout.tab_list,
                     core::TitleBarTarget{core::TitleBarHit::tab_list, 0});
    brush_->SetColor(to_color(frame.palette.muted));
    const auto centre = centre_of(layout.tab_list);
    const float half = static_cast<float>(layout.glyph) / 2.0F;
    const float quarter = half / 2.0F;
    const float stroke = scaled(1.0F);
    context_->DrawLine(D2D1::Point2F(centre.x - half, centre.y - quarter),
                       D2D1::Point2F(centre.x, centre.y + quarter), brush_.Get(), stroke);
    context_->DrawLine(D2D1::Point2F(centre.x, centre.y + quarter),
                       D2D1::Point2F(centre.x + half, centre.y - quarter), brush_.Get(), stroke);
}

void Direct2DRenderer::draw_title_bar(const application::EditorFrame &frame,
                                      const core::TitleBarLayout &layout)
{
    // 帯は D16 で不透明。DWM の Mica は掛けない（#1488）ので、帯の見た目はこの面だけで決まる。
    fill(layout.band, frame.palette.title_bar);
    draw_tabs(frame, layout);
    if (layout.overflowing)
    {
        draw_tab_list(frame, layout);
    }
    draw_add_tab(frame, layout);
    draw_caption_glyphs(layout, frame.palette.muted);
}

// 札の文はタブの経路から core が作り（無題は今の言語の「無題」）、幅の上限を超えれば真ん中を
// 「…」で切る（TabTipLayout の 1 本）。置き場は core::tab_tip_rect で、色はトークンだけ。
void Direct2DRenderer::draw_tab_tip(const application::EditorFrame &frame,
                                    const core::TitleBarLayout &layout)
{
    if (!frame.tab_tip.has_value() || frame.tab_tip.value() >= frame.tabs.size())
    {
        return;
    }
    // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
    if (!panel_formats_drawable(formats_, PanelFormat::tips))
    {
        return;
    }
    const std::size_t tab = frame.tab_tip.value();
    const std::string text = core::tab_tip_text(frame.tabs.at(tab).path, frame.language);
    static_cast<void>(tab_tip_layout_.fitted(*formats_.factory.Get(), formats_.tab_tip.Get(), text,
                                             core::tab_tip_text_limit(layout.band.right, dpi_)));
    const auto paint = tab_tip_layout_.painted(layout, tab, frame.palette, dpi_);
    if (paint.has_value())
    {
        paint_tab_tip(*context_.Get(), brush_.Get(), paint.value());
    }
}

bool Direct2DRenderer::hover_tip_covers(std::int32_t x, std::int32_t y) const
{
    return hover_tip_box_.has_value() && rect_covers(hover_tip_box_.value(), x, y);
}

// hover の札（ADR 0190 の決定 6）。文は frame の値（12 行に切ってある）で、幅の上限で折り返す
// （HoverTipLayout の 1 本）。書式と描く 1 本（paint_tab_tip）はタブの札と同じで、置き場は
// core::hover_tip_rect、色はトークンだけ。
void Direct2DRenderer::draw_hover_tip(const application::EditorFrame &frame,
                                      const core::LayoutRect &area)
{
    hover_tip_box_.reset();
    if (!frame.hover.has_value())
    {
        return;
    }
    // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
    if (!panel_formats_drawable(formats_, PanelFormat::tips))
    {
        return;
    }
    static_cast<void>(hover_tip_layout_.fitted(
        *formats_.factory.Get(), formats_.tab_tip.Get(), frame.hover.value(),
        core::hover_tip_text_limit(core::width_of(area), dpi_)));
    const core::LayoutRect caret{caret_rectangle_.left, caret_rectangle_.top,
                                 caret_rectangle_.right, caret_rectangle_.bottom};
    const auto paint = hover_tip_layout_.painted(caret, area, frame.palette, dpi_);
    if (paint.has_value())
    {
        hover_tip_box_ = paint.value().box;
        paint_tab_tip(*context_.Get(), brush_.Get(), paint.value());
    }
}

namespace
{
// 今の引数（label の中のバイトの範囲）→ UTF-16 の範囲（写せなければ長さ 0）。
[[nodiscard]] DWRITE_TEXT_RANGE signature_emphasis(const core::LspSignature &signature)
{
    const std::string_view label{signature.label};
    const auto begin = core::to_utf16(label.substr(0, signature.active_begin));
    const auto end = core::to_utf16(label.substr(0, signature.active_end));
    if (!begin.has_value() || !end.has_value() || end.value().size() <= begin.value().size())
    {
        return DWRITE_TEXT_RANGE{0, 0};
    }
    return DWRITE_TEXT_RANGE{static_cast<UINT32>(begin.value().size()),
                             static_cast<UINT32>(end.value().size() - begin.value().size())};
}
} // namespace

// 引数の情報の札（#1959・ADR 0191 の決定 6）。hover の札と同じ書式・描く 1 本で、今の引数を
// 太字にする。置き場はキャレットの行の上（入らなければ下）で、補完の一覧が出ていれば一覧の箱を
// 避ける（core::signature_tip_rect）。描く順は補完の一覧と hover の札の後（hover の札とは同時に
// 出ない）。キャレットの矩形が操作中の枠 pane の外（折り返した行の見えていない画面行）なら描かない
// （#1968 のレビュー L-a）。
void Direct2DRenderer::draw_signature_tip(const application::EditorFrame &frame,
                                          const core::LayoutRect &area,
                                          const core::LayoutRect &pane)
{
    const core::LayoutRect caret{caret_rectangle_.left, caret_rectangle_.top,
                                 caret_rectangle_.right, caret_rectangle_.bottom};
    if (!frame.signature.has_value() || !core::caret_rect_in_pane(caret, pane))
    {
        return;
    }
    // 守り: panels_drawn と組（作るのは描く前の panel_formats_ready・#2370 の 2 本目）。
    if (!panel_formats_drawable(formats_, PanelFormat::tips))
    {
        return;
    }
    const core::LspSignature &signature = frame.signature.value();
    static_cast<void>(signature_tip_layout_.fitted(
        *formats_.factory.Get(), formats_.tab_tip.Get(), signature.label,
        core::hover_tip_text_limit(core::width_of(area), dpi_)));
    if (!signature_tip_layout_.emphasized(signature_emphasis(signature)))
    {
        return;
    }
    // 補完の一覧が出ていれば（この frame で先に描いた箱）札はそれを避け、入らなければ出さない
    // （#1968 のレビュー c-M1）。
    const std::optional<core::LayoutRect> avoid =
        completion_layout_.has_value() ? std::optional{completion_layout_.value().first.panel}
                                       : std::nullopt;
    const auto measure = signature_tip_layout_.measured(dpi_);
    const auto box = measure.has_value()
                         ? core::signature_tip_rect(caret, area, measure.value(), avoid)
                         : std::nullopt;
    if (box.has_value())
    {
        paint_tab_tip(*context_.Get(), brush_.Get(),
                      signature_tip_layout_.painted_in(box.value(), frame.palette, dpi_));
    }
}
} // namespace nenenib::ui::win32
