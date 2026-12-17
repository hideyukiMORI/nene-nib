#pragma once

#include "CompletionNoteText.hpp"
#include "DisplayLanguage.hpp"
#include "LayoutRect.hpp"
#include "PaletteRowLayouts.hpp"
#include "PreviewBrushes.hpp"
#include "Theme.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <d2d1.h>
#include <dwrite.h>
#include <memory>
#include <optional>
#include <tuple>
#include <utility>
#include <wrl/client.h>

namespace nenenib::ui::win32
{
// 補完の面の文字組みの保持と、面と説明の欄が使う描画の道具（#2337）。rows は行の種類の単語・名前・
// 補足（PaletteTextRole の焼き方）、marks は焼き方が違う物（当たった字に accent の色を置いた名前・
// 説明の欄の署名と文と追加の編集の 1 行・鍵の文字列の頭に印の 1 バイト）。brushes は文字組みの範囲
// に置く色（当たった字・署名の構文の色）、prose は説明の文の書式（UI の字体 13 DIP・行の高さ
// 20 DIP）、note は説明の欄の 3 つの塊の覚え、kind_width
// は行の頭の種類の短い単語のいちばん広い幅の覚え。捨てるのは保持と書式と幅を
// まとめて（書式の作り直し・面を閉じたとき）。
class CompletionLayouts final
{
  public:
    // それぞれの上限。8 行の印・名前・補足と、送ったときの前後の行。
    static constexpr std::size_t retained = 64;

    // 描く frame の初めに呼ぶ。brush を描画先とテーマに合わせ、表示言語が変われば説明の文の書式を
    // 捨てる。
    [[nodiscard]] HRESULT prepare(ID2D1RenderTarget &target, const core::Theme &theme,
                                  core::DisplayLanguage language);
    [[nodiscard]] const PreviewBrushes &brushes() const noexcept
    {
        return brushes_;
    }
    // 説明の文の書式（無いか dpi が違えば作る・作れなければ nullptr）。
    [[nodiscard]] IDWriteTextFormat *prose(IDWriteFactory &dwrite, std::uint32_t dpi);
    // 説明の欄の塊 1 つ（文字組みと見える行の高さ・物理画素）と 3 つ（署名・追加の 1
    // 行・説明の文）。
    using NoteBlock = std::pair<PaletteRowLayouts::TextLayout, std::int32_t>;
    using NoteBlocks = std::array<NoteBlock, 3>;
    // 説明の欄の覚え: 字の列・欄の内側の最大の大きさ（原点 0）・brush の世代と、3 つの塊。
    using NoteMemo = std::tuple<std::shared_ptr<const core::CompletionNoteText>, core::LayoutRect,
                                std::uint64_t, NoteBlocks>;
    [[nodiscard]] std::optional<NoteMemo> &note() noexcept
    {
        return note_;
    }
    [[nodiscard]] std::optional<std::int32_t> &kind_width() noexcept
    {
        return kind_width_;
    }
    [[nodiscard]] PaletteRowLayouts &rows() noexcept
    {
        return rows_;
    }
    [[nodiscard]] PaletteRowLayouts &marks() noexcept
    {
        return marks_;
    }
    void clear();
    [[nodiscard]] std::size_t size() const noexcept
    {
        return rows_.size() + marks_.size();
    }

  private:
    PaletteRowLayouts rows_{retained};
    PaletteRowLayouts marks_{retained};
    PreviewBrushes brushes_;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> prose_;
    std::uint32_t prose_dpi_ = 0;
    core::DisplayLanguage language_ = core::DisplayLanguage::japanese;
    std::optional<std::int32_t> kind_width_;
    std::optional<NoteMemo> note_;
};
} // namespace nenenib::ui::win32
