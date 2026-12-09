#pragma once

#include "FramePaint.hpp"

#include <cstddef>
#include <cstdint>
#include <d2d1_1.h>
#include <utility>
#include <wrl/client.h>

namespace nenenib::ui::win32
{
// 演出だけが進む frame の下地（ADR 0203 の 2026-12-09 の追補・#2205）。演出の無い窓の絵の写しを
// ID2D1Bitmap1 1 枚（描く先と同じ画素形式・alpha・DPI・大きさ）に持ち、frame ごとに描く先へ
// alpha ごとそのまま写す。renderer が 1 つ所有する。持つのは演出の間だけ（決定 6）。
// - prepared: この frame の描き方を決める（決定 2・3・5）。wanted が偽なら写しを捨てて whole。
//   真なら大きさ size（物理画素）・窓の DPI dpi の写しを用意する（無い・大きさか DPI が違えば
//   捨てて作り直す）。作れない（device の上限を超える・CreateBitmap の失敗）なら whole。
// - record: 写しへ draw を描く（描く先を写しに替え、透明で消して描き、元の描く先へ戻す）。描いて
//   いる間は recording が真（renderer の起動画面がそれを見て演出を描かない）。
// - copy_to: 写しを今の描く先の原点へ写す（混ぜない・D2D1_PRIMITIVE_BLEND_COPY）。変換は恒等の
//   ままで呼ぶ。
// - pictures / discards: 作った回と、持っていた写しを捨てた回（試験が数える口）。
class FrameBackdrop final
{
  public:
    [[nodiscard]] FramePaint prepared(ID2D1DeviceContext &context, bool wanted, D2D1_SIZE_U size,
                                      std::uint32_t dpi);
    // 大きさ size・窓の DPI dpi の写しを持っているか（絵が入っているかは問わない）。
    [[nodiscard]] bool holds(D2D1_SIZE_U size, std::uint32_t dpi) const noexcept;
    // 持っている写しに絵が入っているか（作った直後は偽）。
    [[nodiscard]] bool recorded() const noexcept;
    [[nodiscard]] bool recording() const noexcept;
    template <typename Draw> void record(ID2D1DeviceContext &context, Draw &&draw)
    {
        Microsoft::WRL::ComPtr<ID2D1Image> previous;
        context.GetTarget(&previous);
        context.SetTarget(picture_.Get());
        context.Clear(D2D1::ColorF(0.0F, 0.0F, 0.0F, 0.0F));
        recording_ = true;
        std::forward<Draw>(draw)();
        recording_ = false;
        context.SetTarget(previous.Get());
        recorded_ = true;
    }
    void copy_to(ID2D1DeviceContext &context) const;
    void discard() noexcept;
    [[nodiscard]] std::size_t pictures() const noexcept;
    [[nodiscard]] std::size_t discards() const noexcept;

  private:
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> picture_;
    D2D1_SIZE_U size_{};
    std::uint32_t dpi_ = 0;
    bool recorded_ = false;
    bool recording_ = false;
    std::size_t pictures_ = 0;
    std::size_t discards_ = 0;
};
} // namespace nenenib::ui::win32
