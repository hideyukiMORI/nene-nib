#include "ZenColumn.hpp"

#include "BodyLayout.hpp"
#include "DisplayForm.hpp"
#include "TextLayoutRequest.hpp"
#include "TextViewGeometry.hpp"
#include "ZenLayout.hpp"

namespace nenenib::ui::win32
{
core::PaneLayouts zen_panes(BodyTextLayouts &layouts, const core::EditorSettings &settings,
                            core::LayoutRect client, std::uint32_t dpi)
{
    const auto line_height =
        core::body_layout(core::width_of(client), core::height_of(client), dpi, settings.font_size)
            .line_height;
    // 幅は書式に「0 より大きいか」だけが効く（本文の問いはいつも 1 以上）。
    const auto cell = layouts.cell(application::TextLayoutRequest{
        {}, settings, core::TextViewGeometry{1, line_height, dpi}, core::DisplayForm::text});
    const float advance = cell.has_value() ? cell.value().width : 0.0F;
    return core::zen_pane_layouts(client, dpi, settings.font_size, advance);
}
} // namespace nenenib::ui::win32
