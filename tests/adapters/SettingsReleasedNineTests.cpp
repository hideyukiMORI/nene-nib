// 1.5.0 が書く settings.v9 の見本の試験（ADR 0170 の 2026-12-23 の追補・#2593）。見本を読むと全部の
// 値が戻り、書き戻すと同じバイト列になり、未知の鍵・形の違う値・同じ鍵の 2 行目は拒み、v8 と取り
// 違えず、後から足した鍵の行を 1 つ外すと既定を補う。ファイルに触れない。
#include "SettingsReleasedNineTests.hpp"

#include "DisplayLanguageChoice.hpp"
#include "EditorSettings.hpp"
#include "FinderPreview.hpp"
#include "IndentGuideStyle.hpp"
#include "ListSpace.hpp"
#include "SettingsCodec.hpp"
#include "SettingsFailure.hpp"
#include "SettingsReleasedEightTests.hpp"
#include "SettingsVersion.hpp"
#include "VimKeysChoice.hpp"

#include <array>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests::adapters
{
namespace
{
using nenenib::adapters::win32::decode_settings;
using nenenib::adapters::win32::encode_settings;
using nenenib::adapters::win32::SettingsVersion;
using nenenib::application::SettingsFailure;
using nenenib::core::EditorSettings;

// key の行を外した bytes（行は見本の 2 行目より後ろにある）。
std::string without_key(std::string_view bytes, std::string_view key)
{
    std::string kept(bytes);
    const auto start = kept.find("\n" + std::string(key) + "=") + 1;
    kept.erase(start, kept.find('\n', start) + 1 - start);
    return kept;
}

// key の行の値を value に替えた bytes。
std::string with_value(std::string_view bytes, std::string_view key, std::string_view value)
{
    std::string changed(bytes);
    const auto start = changed.find("\n" + std::string(key) + "=") + 1 + key.size() + 1;
    changed.replace(start, changed.find('\n', start) - start, value);
    return changed;
}

// 外す後から足した鍵（v6 の 9 つ・v7 の 4 つ・v8 の 7 つ・v9 の 2
// つ）と、その欄だけを既定に戻す関数。
using Reset = void (*)(EditorSettings &settings);
using MissingKey = std::pair<std::string_view, Reset>;

constexpr std::array<MissingKey, 22> later_keys{{
    {"caret_motion", [](EditorSettings &settings) { settings.caret_motion = false; }},
    {"caret_motion_time", [](EditorSettings &settings) { settings.caret_motion_time = 120; }},
    {"caret_sparks", [](EditorSettings &settings) { settings.caret_sparks = false; }},
    {"pane_resize_step", [](EditorSettings &settings) { settings.pane_resize_step = 5; }},
    {"pane_resize_step_vim",
     [](EditorSettings &settings) { settings.pane_resize_step_vim = false; }},
    {"indent_guide_style", [](EditorSettings &settings)
     { settings.indent_guide_style = core::IndentGuideStyle::rainbow; }},
    {"indent_guide_color_count",
     [](EditorSettings &settings) { settings.indent_guide_color_count = 4; }},
    {"indent_guide_highlight_current",
     [](EditorSettings &settings) { settings.indent_guide_highlight_current = true; }},
    {"indent_guide_width", [](EditorSettings &settings) { settings.indent_guide_width = 4; }},
    {"list_eol", [](EditorSettings &settings) { settings.list_eol = true; }},
    {"list_tab", [](EditorSettings &settings) { settings.list_tab = true; }},
    {"list_wide_space", [](EditorSettings &settings) { settings.list_wide_space = true; }},
    {"list_space", [](EditorSettings &settings) { settings.list_space = core::ListSpace::trail; }},
    {"shiftwidth", [](EditorSettings &settings) { settings.indent.shift_width = 8; }},
    {"expandtab", [](EditorSettings &settings) { settings.indent.expand_tab = false; }},
    {"shiftround", [](EditorSettings &settings) { settings.indent.shift_round = false; }},
    {"softtabstop", [](EditorSettings &settings) { settings.indent.soft_tab_stop = 0; }},
    {"smartindent", [](EditorSettings &settings) { settings.indent.smart_indent = false; }},
    {"whichwrap", [](EditorSettings &settings) { settings.whichwrap = "b,s"; }},
    {"clipboard", [](EditorSettings &settings) { settings.clipboard_unnamed = true; }},
    {"tabstop",
     [](EditorSettings &settings) { settings.indent.tab_stop = core::TabStop::standard(); }},
    {"vim_keys", [](EditorSettings &settings) { settings.vim_keys = core::VimKeysChoice::ask; }},
}};

// 未知の鍵（まだ無い `textwidth` を含む）と、v6 で足した鍵の公開前の古い名前は全体を拒む。
void verify_refused_keys(Expect expect)
{
    for (const auto extra : {"later_key=1\n", "textwidth=80\n", "list=on\n",
                             "indent_guide_colors=6\n", "indent_guide_active=off\n"})
    {
        const auto refused =
            decode_settings(std::string(released_v9_settings) + extra, SettingsVersion::v9);
        expect(!refused && refused.error() == SettingsFailure::malformed,
               "the 1.5.0 v9 with an unknown or old key is refused");
    }
}

// 凍った v9 の値の形の厳しさ。v8 と v9 で足した鍵の形の違う値と、後から足した鍵の 2 行目は、
// 1.5.0 と同じく全体を拒む（後の版が共用の読みを緩めたらここで落ちる）。
void verify_refused_values(Expect expect)
{
    for (const auto &[key, value] : {std::pair{"shiftwidth", "-1"},
                                     std::pair{"shiftwidth", "04"},
                                     std::pair{"shiftwidth", ""},
                                     std::pair{"shiftwidth", "4x"},
                                     std::pair{"shiftwidth", "2147483648"},
                                     std::pair{"expandtab", "yes"},
                                     std::pair{"expandtab", "On"},
                                     std::pair{"expandtab", ""},
                                     std::pair{"shiftround", "1"},
                                     std::pair{"softtabstop", "-0"},
                                     std::pair{"softtabstop", "+4"},
                                     std::pair{"softtabstop", ""},
                                     std::pair{"smartindent", "Off"},
                                     std::pair{"whichwrap", "b,z"},
                                     std::pair{"clipboard", "unnamedplus"},
                                     std::pair{"clipboard", "on"},
                                     std::pair{"clipboard", "Unnamed"},
                                     std::pair{"tabstop", "0"},
                                     std::pair{"tabstop", "10000"},
                                     std::pair{"tabstop", "04"},
                                     std::pair{"tabstop", ""},
                                     std::pair{"tabstop", "+8"},
                                     std::pair{"vim_keys", ""},
                                     std::pair{"vim_keys", "Vim"},
                                     std::pair{"vim_keys", "on"}})
    {
        const auto broken =
            decode_settings(with_value(released_v9_settings, key, value), SettingsVersion::v9);
        expect(!broken && broken.error() == SettingsFailure::malformed,
               "the frozen v9 refuses a malformed value of a v8 or v9 key");
    }
    for (const auto &[key, _] : later_keys)
    {
        // 見本の同じ行（正しい値）をもう 1 行足す。
        const std::string_view sample = released_v9_settings;
        const auto start = sample.find("\n" + std::string(key) + "=") + 1;
        const auto line = sample.substr(start, sample.find('\n', start) + 1 - start);
        const auto twice =
            decode_settings(std::string(sample) + std::string(line), SettingsVersion::v9);
        expect(!twice && twice.error() == SettingsFailure::malformed,
               "the frozen v9 refuses a second line of a later key");
    }
}

// 版の取り違え: 1.5.0 の v9 を v8 として読まず、1.4.0 の v8 を v9 として読まない。
void verify_versions_kept_apart(Expect expect)
{
    const auto as_v8 = decode_settings(released_v9_settings, SettingsVersion::v8);
    const auto v8_as_v9_read = decode_settings(released_v8_settings, SettingsVersion::v9);
    expect(!as_v8 && as_v8.error() == SettingsFailure::unsupported_version && !v8_as_v9_read &&
               v8_as_v9_read.error() == SettingsFailure::unsupported_version,
           "the 1.5.0 v9 is not read as v8 and the 1.4.0 v8 is not read as v9");
}

// 後から足した 22 の鍵の行をどれか 1 つ外すと、その欄だけが既定になり、ほかの値は見本のまま。
void verify_missing_keys(Expect expect, const EditorSettings &released)
{
    for (const auto &[key, reset] : later_keys)
    {
        const auto read =
            decode_settings(without_key(released_v9_settings, key), SettingsVersion::v9);
        auto wanted = released;
        reset(wanted);
        expect(read && core::same_settings(read.value(), wanted),
               "a 1.5.0 v9 without one later key takes that default and keeps the rest");
    }
}
} // namespace

bool released_v9_values(const EditorSettings &settings)
{
    return settings.theme.has_value() && settings.theme.value().name() == "ubuntu-aubergine" &&
           settings.ui_language == core::DisplayLanguageChoice::english && settings.lsp &&
           settings.explorer && settings.scrolloff == 3 && settings.explorer_width == 320 &&
           settings.features ==
               std::vector<std::string>{
                   "minimap",         "indentguides",    "list",
                   "bracketcolors",   "no_ghosttext",    "no_idleplay",
                   "no_idleplay_pen", "no_dragdrop",     "no_snippets",
                   "no_quicksuggest", "quicksuggestvim", "no_snippettab",
                   "snippettabvim",   "no_autoimport",   "no_autoread",
                   "no_showcmd",      "no_emmet",        "no_emmettab",
                   "emmetmarkdown",   "emmetstrict",     "emmetfirst",
                   "no_closetag",     "emmetjsx",        "no_emmetvue",
                   "no_emmetsvelte",  "typewriter",      "typewriter_electric"} &&
           settings.lsp_commands.size() == 2 && settings.mapleader == "<Space>" &&
           settings.maps.size() == 1 && settings.autoindent &&
           settings.finder_preview == core::FinderPreview::right && settings.caret_motion &&
           settings.caret_motion_time == 200 && settings.caret_sparks &&
           settings.pane_resize_step == 12 && settings.pane_resize_step_vim &&
           settings.indent_guide_style == core::IndentGuideStyle::plain &&
           settings.indent_guide_color_count == 6 && !settings.indent_guide_highlight_current &&
           settings.indent_guide_width == 2 && !settings.list_eol && !settings.list_tab &&
           !settings.list_wide_space && settings.list_space == core::ListSpace::all &&
           settings.indent.shift_width == 4 && settings.indent.expand_tab &&
           settings.indent.shift_round && settings.indent.soft_tab_stop == -1 &&
           settings.indent.smart_indent && settings.whichwrap == "b,s,h,l,<,>,[,]" &&
           !settings.clipboard_unnamed && settings.indent.tab_stop.columns() == 4 &&
           settings.vim_keys == core::VimKeysChoice::windows;
}

void verify_released_v9_codec(Expect expect)
{
    const auto read = decode_settings(released_v9_settings, SettingsVersion::v9);
    expect(read && released_v9_values(read.value()),
           "the 1.5.0 settings.v9 is read with every value");
    expect(read && encode_settings(read.value()) == released_v9_settings,
           "the 1.5.0 settings.v9 is written back as the same bytes");
    verify_refused_keys(expect);
    verify_refused_values(expect);
    verify_versions_kept_apart(expect);
    verify_missing_keys(expect, read.value_or(core::default_editor_settings()));
}
} // namespace nenenib::tests::adapters
