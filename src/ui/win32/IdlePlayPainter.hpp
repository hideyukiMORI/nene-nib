#pragma once

#include "IdlePlayCanvas.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePoint.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::ui::win32
{
// 起動画面の遊びの演出を描く（ADR 0203 の決定 4・6・#2205）。core の純関数が作った絵
// （IdlePlayScene）を、薄さ（background）・線（accent）・字（text）・ペン先（text・切れ目は交互の
// 塗りで穴を抜き、下の幕と起動画面が透ける）の順に重ねる。どれも本文の帯で切る。字の文字組みは
// 1 字（Vim の 1 文字の UTF-8）ずつ作って最大 retained 個保持し、演出が終われば clear で捨てる
// （あふれたら全部を捨てて作り直す・升の高さが変われば字の大きさが変わったので捨てる）。字組みの作り方は呼び手が
// 渡す（製品は本文の書式の BodyTextLayouts::unretained・試験は WIC の描画先の書式）。
class IdlePlayPainter final
{
  public:
    static constexpr std::size_t retained = 256;
    using TextLayout = Microsoft::WRL::ComPtr<IDWriteTextLayout>;

    // make は UTF-8 の 1 字から字組みを作る（作れなければ空の ComPtr）。
    template <typename Make>
    void paint(const core::IdlePlayScene &scene, const IdlePlayCanvas &canvas, const Make &make)
    {
        if (canvas.target == nullptr || canvas.brush == nullptr)
        {
            return;
        }
        if (canvas.cell_height != layout_height_)
        {
            layouts_.clear();
            layout_height_ = canvas.cell_height;
        }
        begin(scene, canvas);
        for (const auto &glyph : scene.glyphs)
        {
            const auto &layout = layout_of(glyph.text, make);
            draw_glyph(glyph, layout.Get(), canvas);
        }
        finish(scene, canvas);
    }

    void clear() noexcept;
    [[nodiscard]] std::size_t held() const noexcept;

    // 升の固定小数（1/256 升）の点を物理画素へ。
    [[nodiscard]] static D2D1_POINT_2F point_of(core::IdlePoint at,
                                                const IdlePlayCanvas &canvas) noexcept;

  private:
    // 帯で切り、薄さと線を描く。
    void begin(const core::IdlePlayScene &scene, const IdlePlayCanvas &canvas);
    // ペン先を描き、切りを外す。
    void finish(const core::IdlePlayScene &scene, const IdlePlayCanvas &canvas);
    static void draw_glyph(const core::IdleGlyph &glyph, IDWriteTextLayout *layout,
                           const IdlePlayCanvas &canvas);
    static void draw_nib(const core::IdleNib &nib, const IdlePlayCanvas &canvas);

    template <typename Make> const TextLayout &layout_of(const std::string &text, const Make &make)
    {
        for (const auto &held : layouts_)
        {
            if (held.first == text)
            {
                return held.second;
            }
        }
        if (layouts_.size() >= retained)
        {
            layouts_.clear();
        }
        layouts_.emplace_back(text, make(text));
        return layouts_.back().second;
    }

    std::vector<std::pair<std::string, TextLayout>> layouts_;
    float layout_height_ = 0.0F;
};
} // namespace nenenib::ui::win32
