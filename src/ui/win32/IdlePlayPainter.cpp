#include "IdlePlayPainter.hpp"

#include "Direct2DRendererDetail.hpp"
#include "IdleNibShape.hpp"
#include "IdleTint.hpp"
#include "RgbaColor.hpp"
#include "Utf8.hpp"

#include <d2d1.h>
#include <wrl/client.h>

#include <cstdint>
#include <span>
#include <string>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
constexpr float unit = 256.0F;

[[nodiscard]] core::RgbColor tint_of(core::IdleTint tint, const core::Palette &palette) noexcept
{
    switch (tint)
    {
    case core::IdleTint::text:
        return palette.text;
    case core::IdleTint::accent:
        return palette.accent;
    }
    std::unreachable();
}

void set_color(const IdlePlayCanvas &canvas, core::RgbColor color, std::uint8_t opacity) noexcept
{
    canvas.brush->SetColor(detail::to_color(core::RgbaColor{color, opacity}));
}

// 多角形を 1 つの図形として足す（先端を原点・高さ 1 の単位の頂点を、向きへ回して tip に置く）。
void add_figure(ID2D1GeometrySink &sink, std::span<const core::IdleNibVertex> shape,
                D2D1_POINT_2F tip, std::pair<D2D1_POINT_2F, D2D1_POINT_2F> axes)
{
    const auto placed = [tip, axes](core::IdleNibVertex vertex) noexcept
    {
        return D2D1::Point2F(tip.x + (vertex.x * axes.first.x) + (vertex.y * axes.second.x),
                             tip.y + (vertex.x * axes.first.y) + (vertex.y * axes.second.y));
    };
    sink.BeginFigure(placed(shape.front()), D2D1_FIGURE_BEGIN_FILLED);
    for (const auto vertex : shape.subspan(1))
    {
        sink.AddLine(placed(vertex));
    }
    sink.EndFigure(D2D1_FIGURE_END_CLOSED);
}
} // namespace

void IdlePlayPainter::clear() noexcept
{
    layouts_.clear();
}

std::size_t IdlePlayPainter::held() const noexcept
{
    return layouts_.size();
}

D2D1_POINT_2F IdlePlayPainter::point_of(core::IdlePoint at, const IdlePlayCanvas &canvas) noexcept
{
    return D2D1::Point2F(canvas.origin.x + ((static_cast<float>(at.x) / unit) * canvas.cell_width),
                         canvas.origin.y +
                             ((static_cast<float>(at.y) / unit) * canvas.cell_height));
}

std::string IdlePlayPainter::utf8_of(char32_t character)
{
    std::string text;
    core::append_utf8(text, character);
    return text;
}

void IdlePlayPainter::begin(const core::IdlePlayScene &scene, const IdlePlayCanvas &canvas)
{
    const auto &band = canvas.band;
    const auto area = D2D1::RectF(static_cast<float>(band.left), static_cast<float>(band.top),
                                  static_cast<float>(band.right), static_cast<float>(band.bottom));
    canvas.target->PushAxisAlignedClip(area, D2D1_ANTIALIAS_MODE_ALIASED);
    if (scene.veil != 0)
    {
        set_color(canvas, canvas.palette.background, scene.veil);
        canvas.target->FillRectangle(area, canvas.brush);
    }
    for (const auto &stroke : scene.strokes)
    {
        set_color(canvas, tint_of(stroke.tint, canvas.palette), stroke.opacity);
        canvas.target->DrawLine(point_of(stroke.from, canvas), point_of(stroke.to, canvas),
                                canvas.brush, canvas.stroke);
    }
}

void IdlePlayPainter::finish(const core::IdlePlayScene &scene, const IdlePlayCanvas &canvas)
{
    if (scene.nib.has_value())
    {
        draw_nib(scene.nib.value(), canvas);
    }
    canvas.target->PopAxisAlignedClip();
}

void IdlePlayPainter::draw_glyph(const core::IdleGlyph &glyph, IDWriteTextLayout *layout,
                                 const IdlePlayCanvas &canvas)
{
    if (layout == nullptr)
    {
        return;
    }
    set_color(canvas, tint_of(glyph.tint, canvas.palette), glyph.opacity);
    canvas.target->DrawTextLayout(point_of(glyph.at, canvas), layout, canvas.brush,
                                  D2D1_DRAW_TEXT_OPTIONS_NONE);
}

// 外の輪郭と切れ目を 1 つの geometry に入れ、交互の規則で切れ目を抜く。向きは長さ 256 の
// heading（表の y 軸を heading に・x 軸をそれを 90 度回した向きに当てる。真下の {0, 256} なら回さ
// ない。表の胴は y が負の側なので、胴は heading の逆へ伸び、先端が heading を向く）。
void IdlePlayPainter::draw_nib(const core::IdleNib &nib, const IdlePlayCanvas &canvas)
{
    Microsoft::WRL::ComPtr<ID2D1Factory> factory;
    canvas.target->GetFactory(factory.GetAddressOf());
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> path;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (factory == nullptr || FAILED(factory->CreatePathGeometry(path.GetAddressOf())) ||
        FAILED(path->Open(sink.GetAddressOf())))
    {
        return;
    }
    const float scale = canvas.nib_height / unit;
    const float hx = static_cast<float>(nib.heading.x) * scale;
    const float hy = static_cast<float>(nib.heading.y) * scale;
    const std::pair axes{D2D1::Point2F(hy, -hx), D2D1::Point2F(hx, hy)};
    const auto tip = point_of(nib.at, canvas);
    sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
    add_figure(*sink.Get(), core::idle_nib_outline, tip, axes);
    add_figure(*sink.Get(), core::idle_nib_slit, tip, axes);
    if (FAILED(sink->Close()))
    {
        return;
    }
    set_color(canvas, canvas.palette.text, nib.opacity);
    canvas.target->FillGeometry(path.Get(), canvas.brush);
}
} // namespace nenenib::ui::win32
