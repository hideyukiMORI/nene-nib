// 演出だけが進む frame の下地（ADR 0203 の 2026-12-09 の追補・#2205）。写しは描く先（swap chain の
// buffer）と同じ画素形式と alpha（B8G8R8A8・premultiplied）・同じ DPI・同じ大きさの target の
// bitmap で、写すときは混ぜずに置き換える（決定 4）。
#include "FrameBackdrop.hpp"

#include <dxgiformat.h>

namespace nenenib::ui::win32
{
FramePaint FrameBackdrop::prepared(ID2D1DeviceContext &context, bool wanted, D2D1_SIZE_U size,
                                   std::uint32_t dpi)
{
    if (!wanted)
    {
        discard();
        return FramePaint::whole;
    }
    if (holds(size, dpi))
    {
        return FramePaint::over_backdrop;
    }
    discard();
    const UINT32 most = context.GetMaximumBitmapSize();
    if (size.width == 0 || size.height == 0 || size.width > most || size.height > most)
    {
        return FramePaint::whole;
    }
    float dpi_x = 0.0F;
    float dpi_y = 0.0F;
    context.GetDpi(&dpi_x, &dpi_y);
    const auto properties = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi_x, dpi_y);
    if (FAILED(context.CreateBitmap(size, nullptr, 0, properties, &picture_)))
    {
        picture_.Reset();
        return FramePaint::whole;
    }
    size_ = size;
    dpi_ = dpi;
    recorded_ = false;
    ++pictures_;
    return FramePaint::over_backdrop;
}

bool FrameBackdrop::holds(D2D1_SIZE_U size, std::uint32_t dpi) const noexcept
{
    return picture_ != nullptr && size_.width == size.width && size_.height == size.height &&
           dpi_ == dpi;
}

bool FrameBackdrop::recorded() const noexcept
{
    return picture_ != nullptr && recorded_;
}

bool FrameBackdrop::recording() const noexcept
{
    return recording_;
}

void FrameBackdrop::copy_to(ID2D1DeviceContext &context) const
{
    if (picture_ == nullptr)
    {
        return;
    }
    const auto extent = picture_->GetSize();
    const auto blend = context.GetPrimitiveBlend();
    context.SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    // 大きさは描く先と同じで、拡大縮小しない最近傍の写しは 1 画素ずつ同じ値になる。
    context.DrawBitmap(picture_.Get(), D2D1::RectF(0.0F, 0.0F, extent.width, extent.height), 1.0F,
                       D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR, nullptr, nullptr);
    context.SetPrimitiveBlend(blend);
}

void FrameBackdrop::discard() noexcept
{
    if (picture_ == nullptr)
    {
        return;
    }
    picture_.Reset();
    recorded_ = false;
    ++discards_;
}

std::size_t FrameBackdrop::pictures() const noexcept
{
    return pictures_;
}

std::size_t FrameBackdrop::discards() const noexcept
{
    return discards_;
}
} // namespace nenenib::ui::win32
