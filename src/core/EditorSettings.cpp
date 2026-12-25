#include "EditorSettings.hpp"

#include "BuiltinThemes.hpp"

namespace nenenib::core
{
bool same_settings(const EditorSettings &left, const EditorSettings &right) noexcept
{
    return left.font_size.points() == right.font_size.points() &&
           left.font_family.text() == right.font_family.text() && left.theme == right.theme &&
           left.guide == right.guide && left.wrapping == right.wrapping &&
           left.ui_language == right.ui_language && left.lsp == right.lsp &&
           left.explorer == right.explorer && left.root == right.root &&
           left.features == right.features && left.lsp_commands == right.lsp_commands &&
           left.maps == right.maps && left.mapleader == right.mapleader &&
           left.ignorecase == right.ignorecase && left.smartcase == right.smartcase &&
           left.relativenumber == right.relativenumber && left.scrolloff == right.scrolloff &&
           left.explorer_width == right.explorer_width && left.autoindent == right.autoindent &&
           left.finder_preview == right.finder_preview && left.caret_motion == right.caret_motion &&
           left.caret_motion_time == right.caret_motion_time &&
           left.caret_sparks == right.caret_sparks &&
           left.pane_resize_step == right.pane_resize_step &&
           left.pane_resize_step_vim == right.pane_resize_step_vim &&
           left.indent_guide_style == right.indent_guide_style &&
           left.indent_guide_color_count == right.indent_guide_color_count &&
           left.indent_guide_highlight_current == right.indent_guide_highlight_current &&
           left.indent_guide_width == right.indent_guide_width && left.list_eol == right.list_eol &&
           left.list_tab == right.list_tab && left.list_wide_space == right.list_wide_space &&
           left.list_space == right.list_space && left.indent == right.indent &&
           left.whichwrap == right.whichwrap && left.clipboard_unnamed == right.clipboard_unnamed &&
           left.vim_keys == right.vim_keys;
}

VimPatternCase search_case(const EditorSettings &settings) noexcept
{
    if (!settings.ignorecase)
    {
        return VimPatternCase::sensitive;
    }
    return settings.smartcase ? VimPatternCase::smart : VimPatternCase::ignore;
}

std::optional<std::size_t> scrolloff_of(std::string_view text) noexcept
{
    constexpr std::size_t digits_limit = 3;
    constexpr std::size_t decimal_base = 10;
    if (text.empty() || text.size() > digits_limit || (text.size() > 1 && text.front() == '0'))
    {
        return std::nullopt;
    }
    std::size_t value = 0;
    for (const char digit : text)
    {
        if (digit < '0' || digit > '9')
        {
            return std::nullopt;
        }
        value = value * decimal_base + static_cast<std::size_t>(digit - '0');
    }
    return value;
}

bool affects_line_height(const EditorSettings &before, const EditorSettings &after) noexcept
{
    return before.font_size.points() != after.font_size.points() ||
           before.font_family.text() != after.font_family.text();
}

bool affects_look(const EditorSettings &before, const EditorSettings &after)
{
    EditorSettings drawn = after;
    drawn.lsp_commands = before.lsp_commands;
    drawn.maps = before.maps;
    drawn.mapleader = before.mapleader;
    drawn.ignorecase = before.ignorecase;
    drawn.smartcase = before.smartcase;
    drawn.autoindent = before.autoindent;
    drawn.finder_preview = before.finder_preview;
    drawn.caret_motion_time = before.caret_motion_time;
    drawn.pane_resize_step = before.pane_resize_step;
    drawn.pane_resize_step_vim = before.pane_resize_step_vim;
    drawn.indent = before.indent;
    drawn.indent.tab_stop = after.indent.tab_stop;
    drawn.whichwrap = before.whichwrap;
    drawn.clipboard_unnamed = before.clipboard_unnamed;
    drawn.vim_keys = before.vim_keys;
    return !same_settings(before, drawn);
}

EditorSettings default_editor_settings()
{
    return EditorSettings{default_font_size(), DisplayText::parse("Cascadia Code").value(),
                          std::nullopt, GuideVisibility::shown};
}

Theme selected_theme(const EditorSettings &settings, Appearance system_appearance) noexcept
{
    if (settings.theme.has_value())
    {
        return settings.theme.value().view();
    }
    return theme_of(theme_for(system_appearance));
}
} // namespace nenenib::core
