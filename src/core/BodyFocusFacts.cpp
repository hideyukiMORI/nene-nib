#include "BodyFocusFacts.hpp"

namespace nenenib::core
{
bool body_holds_focus(const BodyFocusFacts &facts) noexcept
{
    return !facts.input_line && !facts.explorer && !facts.command_palette && !facts.settings_panel;
}
} // namespace nenenib::core
