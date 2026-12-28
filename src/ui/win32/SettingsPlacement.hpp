#pragma once

#include "LayoutRect.hpp"
#include "SettingsLayout.hpp"
#include "SettingsPanelPainter.hpp"
#include "SettingsScrollSettled.hpp"
#include "SettingsView.hpp"

#include <optional>

namespace nenenib::ui::win32
{
// 設定の面の最後に描いた配置（当たりが描画と同じ値を読む）と、描いた後に application へ返す送り
// （#2523）。前の配置と比べ、見えていた焦点の行が外れるときだけ送りを寄せて配置し直す（決めるのは
// core::settings_scroll_kept の 1 本）。
class SettingsPlacement final
{
  public:
    // view を帯 area に置いた、これから描く配置。寄せたら答えを 1 つ持つ。
    const core::SettingsLayout &place(const SettingsPanelPainter &painter,
                                      const application::SettingsView &view,
                                      const core::LayoutRect &area);
    // 最後に置いた配置（面を描いていなければ値なし）。
    [[nodiscard]] const std::optional<core::SettingsLayout> &layout() const noexcept;
    // 寄せた送りの答え。取り出すと空になる。
    [[nodiscard]] std::optional<application::SettingsScrollSettled> take_settled() noexcept;
    // 面を閉じた。
    void reset() noexcept;

  private:
    std::optional<core::SettingsLayout> layout_;
    std::optional<application::SettingsScrollSettled> settled_;
};
} // namespace nenenib::ui::win32
