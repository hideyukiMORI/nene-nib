#pragma once

#include "CompletionFaceLayout.hpp"
#include "CompletionLayouts.hpp"
#include "CompletionNoteLayout.hpp"
#include "CompletionNoteView.hpp"
#include "CompletionRowView.hpp"
#include "CompletionView.hpp"
#include "ContextMenuText.hpp"
#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "PaletteRowLayouts.hpp"
#include "PaletteTextRole.hpp"
#include "RgbColor.hpp"
#include "SyntaxPalette.hpp"

#include <cstddef>
#include <cstdint>
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::ui::win32
{
// 補完の面を描く経路（ADR 0169 の決定 4・ADR 0190 の決定 5）。面は地 panel・縁 1 DIP の
// panel_border・角丸は Ctrl+P の面と同じ 10 DIP。行は左から種類の短い単語（構文の色・
// core::completion_kind_word と core::completion_kind_color・#2337）・候補の名前（text・打った分に
// 当たった字は太字の accent・#2337）・補足（muted・右寄せ・欄があるときだけ・入り切らなければ後ろを
// 「…」で切って頭を残す・#2267）で、
// 選んだ行は current_line の角丸（6 DIP・行の左右 4 DIP の内側）＋ text の 1 DIP の枠（#1929・
// 設定の焦点の行と同じ形・current_line と panel の差は色では見分けられない）。影は付けない。配置は
// core::completion_face_layout の 1 本で、行の文字組みは PaletteRowLayouts の保持から引く（当たった
// 字を太字にした名前と説明の欄の折り返す文は、焼き方が違うので CompletionLayouts の marks
// から引く）。書式は
// 右クリックのメニューと同じ組（名前は面の行の名前の書式・印と補足は鍵の表示の書式）を借りる。
// 説明の欄（paint_note・#2337）は面と同じ地・縁・角丸で、署名（detail）と説明（documentation）を
// 名前の書式で折り返して上から置き、両方あれば間に panel_border の 1 DIP
// の線を引く。欄の高さは中身に 合わせ（core::completion_note_panel）、入り切らない所は切る。 target
// は製品では Direct2D の描画先、tests/ui は WIC の bitmap の描画先。色は Palette と本文の構文
// の色のトークンだけで、足していない（ADR 0008）。
class CompletionPainter final
{
  public:
    CompletionPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                      const ContextMenuText &text, CompletionLayouts &layouts) noexcept;
    void paint(const application::CompletionView &view, const core::CompletionFaceLayout &layout,
               const core::Palette &palette, const core::SyntaxPalette &body);
    // 説明の欄を描き、描いた欄の矩形（窓の当たりに使う）を返す。
    core::LayoutRect paint_note(const application::CompletionNoteView &note,
                                const core::CompletionNoteLayout &layout,
                                const core::Palette &palette);

  private:
    // UI の色と本文の構文の色の組。
    using Colors = std::pair<const core::Palette &, const core::SyntaxPalette &>;
    void paint_row(const application::CompletionRowView &row,
                   const core::CompletionFaceLayout &layout, std::size_t index, Colors colors);
    void write_label(const application::CompletionRowView &row, const core::LayoutRect &area,
                     const core::Palette &palette);
    // 書式と文字組みの焼き方の組。
    using TextStyle = std::pair<IDWriteTextFormat *, PaletteTextRole>;
    void write(std::string_view text, TextStyle style, const core::LayoutRect &area,
               core::RgbColor color);
    void draw(IDWriteTextLayout &layout, const core::LayoutRect &area, core::RgbColor color);
    void accent(IDWriteTextLayout &layout, DWRITE_TEXT_RANGE range, const core::LayoutRect &area,
                core::RgbColor color);
    [[nodiscard]] PaletteRowLayouts::TextLayout made(std::string_view text, TextStyle style,
                                                     const core::LayoutRect &area) const;
    [[nodiscard]] PaletteRowLayouts::TextLayout marked(const application::CompletionRowView &row,
                                                       const core::LayoutRect &area) const;
    [[nodiscard]] PaletteRowLayouts::TextLayout wrapped(std::string_view text,
                                                        const core::LayoutRect &area);
    // 選んだ行の 1 DIP の枠（線の中心を半分だけ内側に置き、行の角丸の中に収める）。
    void frame(const core::LayoutRect &area, core::RgbColor color);
    void fill_panel(const core::LayoutRect &area, const core::Palette &palette);
    [[nodiscard]] float scaled(float dips) const noexcept;

    ID2D1RenderTarget &target_;
    ID2D1SolidColorBrush &brush_;
    ContextMenuText text_;
    PaletteRowLayouts &layouts_;
    PaletteRowLayouts &marks_;
    // 2 つ目の保持の鍵（印・名前の長さ・名前・当たった範囲を畳んだバイト列か、印・文）の作業場。
    std::string marked_key_;
};
} // namespace nenenib::ui::win32
