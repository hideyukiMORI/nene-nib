#pragma once

#include "CompletionFaceLayout.hpp"
#include "CompletionLayouts.hpp"
#include "CompletionNoteLayout.hpp"
#include "CompletionNoteText.hpp"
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
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::ui::win32
{
// 補完の面を描く経路（ADR 0169 の決定 4・ADR 0190 の決定 5）。面は地 panel・縁 1 DIP の
// panel_border・角丸は Ctrl+P の面と同じ 10 DIP。行は左から種類の短い単語（構文の色・
// core::completion_kind_word と core::completion_kind_color・欄の幅はいちばん広い単語を今の書式で
// 測った kind_width・#2337）・空き 8 DIP・候補の名前（text・打った分に当たった字だけを accent の
// 色で 1 回描く・太さは変えない・#2337）・補足（muted・右寄せ・欄があるときだけ・入り切らなければ
// 後ろを「…」で切って頭を残す・#2267）で、選んだ行は current_line の角丸（6 DIP・行の左右 4 DIP
// の内側）＋ text の 1 DIP の枠（#1929）。影は付けない。配置は core::completion_face_layout の
// 1 本で、行の文字組みは CompletionLayouts の保持から引く。書式は右クリックのメニューと同じ組
// （名前は面の行の名前の書式・印と補足は鍵の表示の書式）を借りる。
// 説明の欄（paint_note・#2337）は面と同じ地・縁・角丸で、上から署名（等幅の鍵の書式・構文の色）・
// panel_border の 1 DIP の区切り・説明の文（UI の字体 13 DIP・行の高さ 20・行内コードは等幅で
// 本文の地 background の角丸）・確定で一緒に足す 1 行（muted
// の小さい字）。欄の高さは中身に合わせて上限
// まで（core::completion_note_panel）、はみ出しは行の境目で切り、最後の見える行の終わりを「…」に
// する。本文が 1 行も入らなければ区切りを引かない。target は製品では Direct2D の描画先、tests/ui
// は WIC の bitmap の描画先。色は Palette と本文の構文の色のトークンだけで、足していない
// （ADR 0008）。文字組みの範囲に置く色は CompletionLayouts の brush（描く前に prepare）。
class CompletionPainter final
{
  public:
    CompletionPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                      const ContextMenuText &text, CompletionLayouts &layouts) noexcept;
    // 行の頭の種類の短い単語のいちばん広い字組みの幅（物理画素・覚えが無ければ鍵の書式で測る）。
    [[nodiscard]] std::int32_t kind_width();
    void paint(const application::CompletionView &view, const core::CompletionFaceLayout &layout,
               const core::Palette &palette, const core::SyntaxPalette &body);
    // 説明の欄を描き、描いた欄の矩形（窓の当たりに使う）を返す。
    core::LayoutRect paint_note(const std::shared_ptr<const core::CompletionNoteText> &note,
                                const core::CompletionNoteLayout &layout,
                                const core::Palette &palette);

  private:
    // UI の色と本文の構文の色の組。
    using Colors = std::pair<const core::Palette &, const core::SyntaxPalette &>;
    // 文字組みと、その見える行の高さ（物理画素）の組。
    using Shown = CompletionLayouts::NoteBlock;
    [[nodiscard]] const CompletionLayouts::NoteBlocks &
    note_blocks(const std::shared_ptr<const core::CompletionNoteText> &note,
                const core::LayoutRect &box);
    void paint_row(const application::CompletionRowView &row,
                   const core::CompletionFaceLayout &layout, std::size_t index, Colors colors);
    void write_label(const application::CompletionRowView &row, const core::LayoutRect &area,
                     const core::Palette &palette);
    // 書式と文字組みの焼き方の組。
    using TextStyle = std::pair<IDWriteTextFormat *, PaletteTextRole>;
    void write(std::string_view text, TextStyle style, const core::LayoutRect &area,
               core::RgbColor color);
    void draw(IDWriteTextLayout &layout, const core::LayoutRect &area, core::RgbColor color);
    [[nodiscard]] PaletteRowLayouts::TextLayout made(std::string_view text, TextStyle style,
                                                     const core::LayoutRect &area) const;
    [[nodiscard]] PaletteRowLayouts::TextLayout marked(const application::CompletionRowView &row,
                                                       const core::LayoutRect &area) const;
    // 説明の欄の 3 つの塊。box は欄の内側の幅と、その塊に使える高さ（原点は 0）。
    [[nodiscard]] Shown signature(const core::CompletionNoteText &note,
                                  const core::LayoutRect &box);
    [[nodiscard]] Shown documentation(const core::CompletionNoteText &note,
                                      const core::LayoutRect &box);
    [[nodiscard]] Shown addition(const core::CompletionNoteText &note, const core::LayoutRect &box);
    // 説明の文の行内コードの地（見える行の中だけ）。
    void shade_code(const core::CompletionNoteText &note, IDWriteTextLayout &layout,
                    const core::LayoutRect &area, const core::Palette &palette);
    // 行内コードの外接の矩形の地（見える行の中の矩形だけ・字の左右へ inset 広げる）。
    void boxes_in(std::span<const DWRITE_HIT_TEST_METRICS> boxes, const core::LayoutRect &area,
                  float inset);
    // 折り返す塊を box の高さで行の境目に切り、はみ出せば最後の見える行の終わりを「…」にする。
    [[nodiscard]] PaletteRowLayouts::TextLayout fitted(PaletteRowLayouts::TextLayout layout,
                                                       IDWriteTextFormat &format,
                                                       const core::LayoutRect &box) const;
    // 塊を inner の左・top に描き、描いた高さ（見える行が無ければ 0）を返す。
    [[nodiscard]] std::int32_t place(const Shown &shown, const core::LayoutRect &inner,
                                     std::int32_t top, core::RgbColor color);
    // 選んだ行の 1 DIP の枠（線の中心を半分だけ内側に置き、行の角丸の中に収める）。
    void frame(const core::LayoutRect &area, core::RgbColor color);
    void fill_panel(const core::LayoutRect &area, const core::Palette &palette);
    [[nodiscard]] float scaled(float dips) const noexcept;

    ID2D1RenderTarget &target_;
    ID2D1SolidColorBrush &brush_;
    ContextMenuText text_;
    CompletionLayouts &layouts_;
    // 2 つ目の保持の鍵（印・brush の世代・文・範囲を畳んだバイト列）の作業場。
    std::string marked_key_;
};
} // namespace nenenib::ui::win32
