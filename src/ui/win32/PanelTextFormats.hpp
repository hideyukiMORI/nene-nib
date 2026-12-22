#pragma once

#include "EditorFrame.hpp"
#include "PanelFormat.hpp"
#include "TextFormatBox.hpp"
#include "TextFormatRequest.hpp"
#include "TimingPort.hpp"

#include <cstdint>
#include <dwrite_3.h>
#include <wrl/client.h>

namespace nenenib::ui::win32
{
// 画面の文字の書式を作る小道具（renderer の起動の書式と面の書式が同じ 1 本を使う・#2370）。
// - present_family: preferred の字体が系の一覧にあればそれ、無ければ fallback（ADR 0008 の決定
// 6）。
// - made_text_format: 箱の factory と表示言語の locale で、大きさ size_dips に DPI を掛けた書式。
// - trimmed_by_character: 入りきらない文字列を文字単位で切って末尾に「…」を付ける設定。
[[nodiscard]] const wchar_t *present_family(IDWriteFactory7 &factory, const wchar_t *preferred,
                                            const wchar_t *fallback);
[[nodiscard]] HRESULT made_text_format(const TextFormatBox &box, std::uint32_t dpi,
                                       const TextFormatRequest &request,
                                       Microsoft::WRL::ComPtr<IDWriteTextFormat> &format);
[[nodiscard]] HRESULT trimmed_by_character(IDWriteFactory7 &factory, IDWriteTextFormat *format);

// その frame が描く面（判定の 1 か所）。描く側の入口の条件と同じ値を読む。
[[nodiscard]] PanelsDrawn panels_drawn(const application::EditorFrame &frame);
// 群の書式を作り終えているか（作りかけは panel_formats_ready が捨てるので、群の 1 つ目で決まる）。
[[nodiscard]] bool panel_formats_made(const TextFormatBox &box, PanelFormat panel) noexcept;
// 群の書式を捨てる。書式を借りる保持（行の文字組み・ステータスの枠）を先に消してから呼ぶ（ADR
// 0070）。
void forget_panel_formats(TextFormatBox &box, PanelFormat panel) noexcept;
// 描く側の入口の守り（panels_drawn
// と組・入口はここだけを通す）。群を作ってあれば真。作っていなければ 偽で、箱の missed_panels を 1
// 足す（判定が描く側の条件とずれた印・試験と Debug で読む）。描かずに
// 返すだけで、描く途中で書式を作らない。
[[nodiscard]] bool panel_formats_drawable(TextFormatBox &box, PanelFormat panel) noexcept;

// 箱の口（#2370 の 2 本目・ADR 0132 の 2026-12-22 の追補）。drawn の面のうち、まだ作っていない群を
// 作る。群ごとに panel_formats_started と panel_milestone を打つ（作ってあれば何も打たない）。
// 作れなければ、その群を捨てて偽（renderer は描画の失敗の道へ返す・ADR 0133）。
// 箱の factory・表示言語・本文の字体（font_family）と dpi で作る。描く前（BeginDraw の前）に呼ぶ。
[[nodiscard]] bool panel_formats_ready(TextFormatBox &box, const PanelsDrawn &drawn,
                                       std::uint32_t dpi, application::TimingPort &timing);
} // namespace nenenib::ui::win32
