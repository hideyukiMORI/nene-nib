#pragma once

#include "BodyTextLayout.hpp"
#include "BodyTextStyle.hpp"
#include "PrimaryFontCoverage.hpp"
#include "TextLayoutPort.hpp"

#include <array>
#include <dwrite_3.h>
#include <expected>
#include <limits>
#include <optional>
#include <variant>
#include <vector>
#include <wrl/client.h>

namespace nenenib::ui::win32
{
// 合成ルートが1つを持ち、applicationの位置解決とrendererが同じ資源を借りる。
// 構築ではOS資源を作らない。最初に文字組みが必要になったときだけ初期化する。
class BodyTextLayouts final : public application::TextLayoutPort
{
  public:
    using TextLayout = Microsoft::WRL::ComPtr<IDWriteTextLayout>;
    [[nodiscard]] std::expected<std::size_t, application::TextLayoutFailure>
    rows(const application::TextLayoutRequest &request) override;
    [[nodiscard]] std::expected<core::TextLocation, application::TextLayoutFailure>
    locate(const application::TextLayoutRequest &request, core::DisplayCaret caret) override;
    [[nodiscard]] std::expected<core::DisplayCaret, application::TextLayoutFailure>
    hit(const application::TextLayoutRequest &request, core::TextLocation point) override;
    [[nodiscard]] std::expected<application::TextRow, application::TextLayoutFailure>
    row(const application::TextLayoutRequest &request,
        std::variant<core::Column, std::size_t> target) override;
    // request.form の書式の `0` の幅と行高。格子は等幅の書式（設定の字体が等幅ならそれ、
    // でなければ候補の列 grid_fonts の定数・grid_family）の 1 升（ADR 0140 の決定 4〜6・
    // D58）。text は本文の書式の字幅で、巨大な行の窓の x の見積もりに使う（ADR 0139）。
    [[nodiscard]] std::expected<application::TextCell, application::TextLayoutFailure>
    cell(const application::TextLayoutRequest &request) override;
    [[nodiscard]] std::expected<TextLayout, application::TextLayoutFailure>
    get(const application::TextLayoutRequest &request);
    // 本文の書式の字組みを 1 つ作って返し、保持しない（現在 / 直前の frame の枠を食わない）。
    // 折り返さない（幅を越えた字は描く側が欄の右端で切る）。ゴーストテキスト（ADR 0200 の決定 3）
    // のように frame ごとに文字列が変わる重ね描き用で、位置の解決には使わない。
    [[nodiscard]] std::expected<TextLayout, application::TextLayoutFailure>
    unretained(const application::TextLayoutRequest &request);
    // 描画時だけ字形を保持する。位置を調べただけの画面外の行には字形を複製しない。
    // top / bottom は描く範囲の縦（layout の座標）。その外の run は集めない（#528）。
    [[nodiscard]] const BodyTextLayout *glyphs_of(IDWriteTextLayout *layout, float left = 0,
                                                  float top = std::numeric_limits<float>::lowest(),
                                                  float bottom = std::numeric_limits<float>::max());
    void begin_frame();
    void end_frame();
    // 書式 form の空白の幅（物理画素・ADR 0193 の決定 9）。書式の鍵ごとに 1
    // 回測った値で、まだ書式を 作っていなければ値なし（get の後に読む）。Tab の止まりはこの幅の
    // Tab の幅倍。
    [[nodiscard]] std::optional<float> space_width(core::DisplayForm form) const noexcept;
    // 書式 form で Tab の幅 stop の止まりの間隔（物理画素・make_layout が SetIncrementalTabStop に
    // 渡す値・空白の幅の stop 倍）。不可視文字の印の升が本文と同じ止まりを引く（ADR 0193 の
    // 決定 10）。
    [[nodiscard]] std::optional<float> tab_stop_width(core::DisplayForm form,
                                                      core::TabStop stop) const noexcept;

  private:
    using TextFormat = Microsoft::WRL::ComPtr<IDWriteTextFormat>;
    [[nodiscard]] std::expected<void, application::TextLayoutFailure>
    prepare(const application::TextLayoutRequest &request);
    [[nodiscard]] bool matches_style(const application::TextLayoutRequest &request) const;
    [[nodiscard]] HRESULT make_format(const application::TextLayoutRequest &request);
    [[nodiscard]] std::wstring family(std::string_view requested) const;
    [[nodiscard]] bool exists(const std::wstring &name) const;
    // 格子の等幅の字体（ADR 0140 の決定 6）。Cascadia Mono → Consolas → 本文の字体。
    [[nodiscard]] std::wstring grid_family(std::string_view requested) const;
    [[nodiscard]] HRESULT make_grid_format(const application::TextLayoutRequest &request);
    [[nodiscard]] HRESULT finish_format(IDWriteTextFormat *format,
                                        const application::TextLayoutRequest &request,
                                        core::DisplayForm form);
    [[nodiscard]] IDWriteTextFormat *format_of(const application::TextLayoutRequest &request);
    void attach_fallback(IDWriteTextFormat *format);
    [[nodiscard]] HRESULT set_spacing(IDWriteTextFormat *format,
                                      const application::TextLayoutRequest &request,
                                      core::DisplayForm form);
    // 格子の画面行の字形を升の左端へ置く。cluster ごとの送りを request.cells の升の幅に合わせる。
    // 主字体に無い文字の連続区間に OS が選ぶ字体を範囲で先に当てる（ADR
    // 0142）。最初の問い合わせの前。
    [[nodiscard]] HRESULT assign_fallback(IDWriteTextLayout *layout, const std::wstring &wide,
                                          const application::TextLayoutRequest &request);
    // 問いの Tab の幅を layout に当てる（書式ではなく layout ごと・ADR 0045 の追補）。
    [[nodiscard]] HRESULT place_tab_stop(IDWriteTextLayout *layout,
                                         const application::TextLayoutRequest &request) const;
    [[nodiscard]] HRESULT align_cells(IDWriteTextLayout *layout, const std::wstring &wide,
                                      const application::TextLayoutRequest &request);
    [[nodiscard]] std::expected<BodyTextLayout, application::TextLayoutFailure>
    make_layout(const application::TextLayoutRequest &request);
    [[nodiscard]] TextLayout retain(BodyTextLayout entry);
    [[nodiscard]] BodyTextLayout *find(IDWriteTextLayout *layout);

    Microsoft::WRL::ComPtr<IDWriteFactory7> factory_;
    TextFormat format_;
    // 格子の等幅の書式。格子の文書を最初に描くときだけ作り、書式が変われば prepare が消す。
    TextFormat grid_format_;
    // 書式ごとの主字体の表（ADR 0142 の決定 2）。書式を作り直すときに捨てる。
    std::optional<PrimaryFontCoverage> coverage_;
    std::optional<PrimaryFontCoverage> grid_coverage_;
    std::optional<BodyTextStyle> style_;
    std::vector<BodyTextLayout> current_;
    std::vector<BodyTextLayout> previous_;
    // 描画前に作った layout（ADR 0114 の 2026-11-20 の追補・#1902）。論理行の名札ごとに最後の 1 本
    // （名札の無い問いは全体で 1 本）で、本数の上限は直前の描画の本数（見えている行数）。打鍵の
    // 連打で同じ行の途中の文字列を溜めない。
    std::vector<BodyTextLayout> pending_;
    // 書式ごとに 1 回だけ測る 1 升（添字は DisplayForm）。書式が変われば prepare が消す。
    std::array<std::optional<application::TextCell>, 2> cells_{};
    // 書式ごとに 1 回だけ測る空白の幅（物理画素・添字は DisplayForm）。set_spacing が測って置き、
    // 書式が変われば prepare が消す（ADR 0193 の決定 9）。
    std::array<std::optional<float>, 2> spaces_{};
    bool collecting_ = false;
};
} // namespace nenenib::ui::win32
