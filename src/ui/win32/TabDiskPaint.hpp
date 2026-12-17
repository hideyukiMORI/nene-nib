#pragma once

#include <d2d1.h>
#include <dwrite.h>

#include <cmath>
#include <limits>

namespace nenenib::ui::win32
{
// タブの題名の外の変更の印（ADR 0202 の決定 7・#2327）。製品の renderer と tests/ui が同じ 1 本を
// 通る。

// 外で消えたファイルの題名の layout の全部に取り消し線を引く（missing）。帯の題名の保持の layout
// には使わない（その frame だけの layout に引く）。
inline void strike_title(IDWriteTextLayout *layout)
{
    if (layout != nullptr)
    {
        static_cast<void>(layout->SetStrikethrough(
            TRUE, DWRITE_TEXT_RANGE{0, std::numeric_limits<UINT32>::max()}));
    }
}

// 外でも変わっているタブ（diverged）の印 mark を題名の欄 title の左上に brush の色（呼び手が本文の
// テーマの warning
// を置く）で描き、欄に切り抜く。返すのは印の幅（後ろの空白を含めて切り上げた物理画素）で、題名の欄をこの幅だけ詰める。
// 描けなければ 0。Target は ID2D1RenderTarget（製品は device context）。
template <typename Target>
[[nodiscard]] float paint_outside_mark(Target &target, ID2D1SolidColorBrush *brush,
                                       IDWriteTextLayout *mark, const D2D1_RECT_F &title)
{
    DWRITE_TEXT_METRICS metrics{};
    if (mark == nullptr || FAILED(mark->GetMetrics(&metrics)))
    {
        return 0.0F;
    }
    target.PushAxisAlignedClip(title, D2D1_ANTIALIAS_MODE_ALIASED);
    target.DrawTextLayout(D2D1::Point2F(title.left, title.top), mark, brush);
    target.PopAxisAlignedClip();
    return std::ceil(metrics.widthIncludingTrailingWhitespace);
}
} // namespace nenenib::ui::win32
