#pragma once

#include "LayoutRect.hpp"
#include "Palette.hpp"
#include "PaletteRowLayouts.hpp"
#include "RgbColor.hpp"
#include "SettingsPanelText.hpp"
#include "UiMessage.hpp"
#include "VimKeysLayout.hpp"
#include "VimKeysQuestion.hpp"

#include <cstddef>
#include <cstdint>
#include <d2d1.h>
#include <dwrite.h>
#include <string>
#include <string_view>

namespace nenenib::ui::win32
{
// Vim のモードの鍵の問いの面を描く経路（ADR 0210 の決定 6・#2476）。後ろの本文に title_bar の色の
// 薄い幕を掛け、地 panel・枠 panel_border のカードに、見出し・説明・3 列の表・失う物の注・Esc の
// 案内と、右下のボタン 2 つを描く。焦点のボタンは accent の地と text の枠、焦点の側の列は text・
// もう片方の列は muted。書式は設定の面の 7 つ（SettingsPanelFormats）をそのまま使う。
// 配置は core::vim_keys_layout の 1 本（窓の当たりと同じ矩形）で、折り返した後の高さと鍵・ボタンの
// 幅は arranged が測って渡す。target は製品では Direct2D の描画先、tests/ui は WIC の bitmap の
// 描画先。色は Palette のトークンだけ（ADR 0008）。
class VimKeysPainter final
{
  public:
    // 保持の上限。表の 9 行 × 3 列と、見出し・文・ボタンを、測る広い箱と列の幅の箱の 2 通りずつ。
    static constexpr std::size_t retained = 96;

    VimKeysPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                   const SettingsPanelText &text, PaletteRowLayouts &layouts) noexcept;
    // 文字を測って配置を作る。area は面を置ける帯（タイトルバーの下からステータスバーの上）。
    [[nodiscard]] core::VimKeysLayout arranged(const application::VimKeysQuestion &question,
                                               const core::LayoutRect &area) const;
    void paint(const application::VimKeysQuestion &question, const core::VimKeysLayout &layout,
               const core::Palette &palette);
    // 幅 limit で折り返した高さ（arranged と tests/ui が同じ 1 本で測る）。
    [[nodiscard]] std::int32_t height(std::string_view text, IDWriteTextFormat *format,
                                      std::int32_t limit) const;

  private:
    void paint_table(const application::VimKeysQuestion &question,
                     const core::VimKeysLayout &layout);
    void paint_buttons(const application::VimKeysQuestion &question,
                       const core::VimKeysLayout &layout);
    void paint_button(std::string_view label, const core::LayoutRect &box, bool focused);
    void paint_close(const core::LayoutRect &box);
    // 送りの帯があるとき、右の余白に今の位置の印を描く。
    void paint_scroll(const core::VimKeysLayout &layout);

    [[nodiscard]] std::string_view said(core::UiMessage message) const noexcept;
    [[nodiscard]] PaletteRowLayouts::TextLayout
    composed(std::string_view text, IDWriteTextFormat *format, std::int32_t limit) const;
    [[nodiscard]] std::int32_t width(std::string_view text, IDWriteTextFormat *format) const;
    void write(std::string_view text, IDWriteTextFormat *format, const core::LayoutRect &area,
               core::RgbColor color);
    void fill(const core::LayoutRect &area, core::RgbColor color);
    void fill_rounded(const core::LayoutRect &area, core::RgbColor color);
    void outline(const core::LayoutRect &area, core::RgbColor color);
    [[nodiscard]] float scaled(float dips) const noexcept;

    ID2D1RenderTarget &target_;
    ID2D1SolidColorBrush &brush_;
    SettingsPanelText text_;
    PaletteRowLayouts &layouts_;
    core::Palette palette_{};
};
} // namespace nenenib::ui::win32
