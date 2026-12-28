#include "SettingsPlacement.hpp"

#include "SettingsPanel.hpp"

#include <optional>
#include <utility>

namespace nenenib::ui::win32
{
const core::SettingsLayout &SettingsPlacement::place(const SettingsPanelPainter &painter,
                                                     const application::SettingsView &view,
                                                     const core::LayoutRect &area)
{
    auto next = painter.arranged(view, area);
    const auto kept = layout_.has_value()
                          ? core::settings_scroll_kept(layout_.value(), next, view.focused)
                          : next.scroll;
    if (kept != next.scroll)
    {
        auto moved = view;
        moved.scroll = kept;
        next = painter.arranged(moved, area);
        settled_ = application::SettingsScrollSettled{kept};
    }
    return layout_.emplace(std::move(next));
}

const std::optional<core::SettingsLayout> &SettingsPlacement::layout() const noexcept
{
    return layout_;
}

std::optional<application::SettingsScrollSettled> SettingsPlacement::take_settled() noexcept
{
    return std::exchange(settled_, std::nullopt);
}

void SettingsPlacement::reset() noexcept
{
    layout_.reset();
    settled_.reset();
}
} // namespace nenenib::ui::win32
