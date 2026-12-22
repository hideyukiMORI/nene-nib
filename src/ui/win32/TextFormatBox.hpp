#pragma once

#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "EditorSettings.hpp"
#include "FontSize.hpp"

#include <cstdint>
#include <dwrite_3.h>
#include <optional>
#include <wrl/client.h>

namespace nenenib::ui::win32
{
// renderer の画面の文字の書式の箱（#2370・ADR 0132 の 2026-12-19 の追補）。
// DirectWrite の factory と起動で作る 24 の書式は device に依らない資源なので、
// 仮の renderer（WARP）の箱を本物の renderer へ渡して作り直さない。
// dpi・language・font_size・font_family は書式を作ったときの値で、作り直すかの鍵。
// whole は最後の作り直しが終わりまで通ったとき真（途中で落ちた箱は渡さない）。
// 書式の同一性（ポインタ）はステータスの枠（ADR 0070）と行の保持の鍵なので、渡した箱は同じ物の
// まま使う（複製は参照を数えるだけで、書式を作らない）。描く間に書式を変えない。
// 普通の最初の frame に出ない面の書式（PanelFormat の 5 群・10 の書式）は起動では作らず、その面を
// 最初に描く frame で箱の口 panel_formats_ready が作る（#2370 の 2 本目・ADR 0132 の 2026-12-22 の
// 追補）。作っていない間は空のポインタ。
struct TextFormatBox final
{
    Microsoft::WRL::ComPtr<IDWriteFactory7> factory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tab;
    // プレビューのタブの題名（ADR 0179 の決定 10）。tab と同じ字体・大きさ・省略記号の斜体。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tab_transient;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> toggle;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> status;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> mode;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> command;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> gutter;
    // 面の行の右端の鍵。本文の字体・UI の大きさ・左寄せ（幅を測るので右寄せにしない）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> key;
    // エクスプローラーの面の名前（UI の字体・タブの題名と同じ大きさ・文字単位の省略記号・ADR 0162・
    // #1390）。strong は semibold（ルート名とアクティブな文書）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> explorer;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> explorer_strong;
    // 全文検索の当たりの行の上の段（本文の字体・12.5 DIP）と下の段（UI の字体・11 DIP）と進み具合
    // （UI の字体・11.5 DIP の右寄せ・ADR 0167 の決定 5）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> hit_line;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> hit_place;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> palette_progress;
    // プレビュー欄の本文と行番号と見出しの名前とほかの文（ADR 0189 の決定 5）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> preview_line;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> preview_number;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> preview_name;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> preview_note;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> guide_key;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> guide_label;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> guide_note;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> guide_status;
    // Zen の下の 1 行（案内の注と同じ字体と大きさ・中央寄せ・文字単位の省略記号・#2358）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> zen_line;
    // 起動画面の題（UI の字体・本文の字の 1.5 倍・ADR 0172 の決定 5）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> start_title;
    // タブの札の文（#1789）。
    Microsoft::WRL::ComPtr<IDWriteTextFormat> tab_tip;
    std::uint32_t dpi = 96;
    // 画面の文字の書式を作った表示言語（locale の鍵・ADR 0123 の追補 2026-11-13 の決定 9）。
    core::DisplayLanguage language = core::DisplayLanguage::japanese;
    // 本文の字体の書式の鍵。設定の所有者は EditorState（ADR 0020）。
    core::FontSize font_size = core::default_font_size();
    core::DisplayText font_family = core::default_editor_settings().font_family;
    bool whole = false;
    // 描く側の入口の守り（panel_formats_drawable）が、作っていない面の書式に当たった回数。0 のまま
    // が正しい（panels_drawn と描く側の条件が組になっている印・#2370 の 2 本目）。
    std::uint32_t missed_panels = 0;
};

// 渡された箱をそのまま使うかの判定の 1 か所（#2370）。作り終えた箱で、DPI と表示言語が今の窓と
// 同じときだけ渡す（違えば値なしで、受け手が作り直す）。本文の字体（font_size・font_family）は
// 箱が持ったまま渡り、受け手の set_font が frame の設定と比べて違えば本文の書式を作り直す
// （起動の仮の renderer と同じ道）。
[[nodiscard]] inline std::optional<TextFormatBox>
handed_text_formats(const std::optional<TextFormatBox> &handed, std::uint32_t dpi,
                    core::DisplayLanguage language)
{
    if (!handed.has_value())
    {
        return std::nullopt;
    }
    const auto &box = handed.value();
    if (!box.whole || box.dpi != dpi || box.language != language)
    {
        return std::nullopt;
    }
    return box;
}
} // namespace nenenib::ui::win32
