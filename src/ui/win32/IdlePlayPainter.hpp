#pragma once

#include "IdlePlayCanvas.hpp"
#include "IdlePlayScene.hpp"
#include "IdlePoint.hpp"

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>

namespace nenenib::ui::win32
{
// 起動画面の遊びの演出を描く（ADR 0203 の決定 4・6・#2205）。core の純関数が作った絵
// （IdlePlayScene）を、薄さ（background）・線（accent）・字（text）・ペン先（text・切れ目は交互の
// 塗りで穴を抜き、下の幕と起動画面が透ける）の順に重ねる。どれも本文の帯で切る。字の文字組みは
// 1 字（Vim の 1 文字の UTF-8）ずつ作って保持し、演出が終われば clear で捨てる（升の高さが変われば
// 字の大きさが変わったので捨てる）。retained 個に達したら、今の frame で使っていない物だけを捨てる
// （C は起動画面の字を全部同時に描くので、1 つの場面が要る字の種類が retained を超えうる。今の
// frame の字は捨てないので、同じ字の続く frame は作り直さない・保持はその場面の字の種類まで伸びる・
// 独立レビュー m1）。字組みの作り方は呼び手が渡す（製品は本文の書式の
// BodyTextLayouts::unretained・試験は WIC の描画先の書式）。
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
        ++painting_;
        begin(scene, canvas);
        for (const auto &glyph : scene.glyphs)
        {
            const auto &layout = layout_of(glyph.text, make);
            draw_glyph(glyph, layout.Get(), canvas);
        }
        finish(scene, canvas);
    }

    void clear() noexcept;
    // 絵が下の起動画面を隠し切るか（#2205）。幕（veil）が不透明なら、begin が本文の帯（起動画面の
    // 切りと同じ矩形）を地の色で塗り潰すので、下に何を描いても画素は同じになる。
    [[nodiscard]] static bool covers(const core::IdlePlayScene &scene) noexcept;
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
        for (auto &[held, layout, painted] : layouts_)
        {
            if (held == text)
            {
                painted = painting_;
                return layout;
            }
        }
        if (layouts_.size() >= retained)
        {
            std::erase_if(layouts_, [this](const HeldLayout &held)
                          { return std::get<2>(held) != painting_; });
        }
        layouts_.emplace_back(text, make(text), painting_);
        return std::get<1>(layouts_.back());
    }

    // 字・字組み・最後に使った描画の番号。
    using HeldLayout = std::tuple<std::string, TextLayout, std::uint32_t>;
    std::vector<HeldLayout> layouts_;
    std::uint32_t painting_ = 0;
    float layout_height_ = 0.0F;
};
} // namespace nenenib::ui::win32
