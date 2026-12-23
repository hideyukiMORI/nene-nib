// 1.3.0 が書く settings.v7 の見本の試験（ADR 0170 と ADR 0193 の 2026-11-24 の追補・#2111）。
// 見本を読むと全部の値が戻り、書き戻すと同じバイト列になり、未知の鍵・形の違う値・同じ鍵の 2 行目は
// 拒み、v6 と取り違えず、後から足した鍵の行を 1 つ外すと既定を補う。ファイルに触れない。
#include "SettingsReleasedSevenTests.hpp"

#include "DisplayLanguageChoice.hpp"
#include "EditorSettings.hpp"
#include "FinderPreview.hpp"
#include "IndentGuideStyle.hpp"
#include "ListSpace.hpp"
#include "SettingsCodec.hpp"
#include "SettingsFailure.hpp"
#include "SettingsReleasedSixTests.hpp"
#include "SettingsVersion.hpp"
#include "SettingsVersionEightTests.hpp"
#include "SettingsVersionNineTests.hpp"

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

// 外す後から足した鍵（v6 の 9 つと v7 の 4 つ）と、その欄だけを既定に戻す関数。
using Reset = void (*)(EditorSettings &settings);
using MissingKey = std::pair<std::string_view, Reset>;

constexpr std::array<MissingKey, 13> later_keys{{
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
}};

// 未知の鍵（v8 で足す予定の鍵を含む）と、v6 で足した鍵の公開前の古い名前は全体を拒む。
void verify_refused_keys(Expect expect)
{
    for (const auto extra : {"later_key=1\n", "shiftwidth=4\n", "expandtab=on\n",
                             "indent_guide_colors=6\n", "indent_guide_active=off\n", "list=on\n"})
    {
        const auto refused =
            decode_settings(std::string(released_v7_settings) + extra, SettingsVersion::v7);
        expect(!refused && refused.error() == SettingsFailure::malformed,
               "the 1.3.0 v7 with an unknown or old key is refused");
    }
}

// 凍った v7 の値の形の厳しさ。v7 で足した 4 つの鍵の形の違う値と、後から足した鍵の 2 行目は、
// 1.3.0 と同じく全体を拒む（後の版が共用の読みを緩めたらここで落ちる）。
void verify_refused_values(Expect expect)
{
    for (const auto &[key, value] :
         {std::pair{"list_eol", "yes"}, std::pair{"list_eol", ""}, std::pair{"list_tab", "1"},
          std::pair{"list_tab", "Off"}, std::pair{"list_wide_space", "On"},
          std::pair{"list_space", "trailing"}, std::pair{"list_space", ""},
          std::pair{"list_space", "All"}})
    {
        const auto broken =
            decode_settings(with_value(released_v7_settings, key, value), SettingsVersion::v7);
        expect(!broken && broken.error() == SettingsFailure::malformed,
               "the frozen v7 refuses a malformed value of a v7 key");
    }
    for (const auto &[key, _] : later_keys)
    {
        // 見本の同じ行（正しい値）をもう 1 行足す。
        const std::string_view sample = released_v7_settings;
        const auto start = sample.find("\n" + std::string(key) + "=") + 1;
        const auto line = sample.substr(start, sample.find('\n', start) + 1 - start);
        const auto twice =
            decode_settings(std::string(sample) + std::string(line), SettingsVersion::v7);
        expect(!twice && twice.error() == SettingsFailure::malformed,
               "the frozen v7 refuses a second line of a later key");
    }
}

// 版の取り違え: 1.3.0 の v7 を v6 として読まず、1.2.0 の v6 を v7 として読まない。
void verify_versions_kept_apart(Expect expect)
{
    const auto as_v6 = decode_settings(released_v7_settings, SettingsVersion::v6);
    const auto v6_as_v7 = decode_settings(released_v6_settings, SettingsVersion::v7);
    expect(!as_v6 && as_v6.error() == SettingsFailure::unsupported_version && !v6_as_v7 &&
               v6_as_v7.error() == SettingsFailure::unsupported_version,
           "the 1.3.0 v7 is not read as v6 and the 1.2.0 v6 is not read as v7");
}

// 後から足した 13 の鍵の行をどれか 1 つ外すと、その欄だけが既定になり、ほかの値は見本のまま。
void verify_missing_keys(Expect expect, const EditorSettings &released)
{
    for (const auto &[key, reset] : later_keys)
    {
        const auto read =
            decode_settings(without_key(released_v7_settings, key), SettingsVersion::v7);
        auto wanted = released;
        reset(wanted);
        expect(read && core::same_settings(read.value(), wanted),
               "a 1.3.0 v7 without one later key takes that default and keeps the rest");
    }
}
} // namespace

bool released_v7_values(const EditorSettings &settings)
{
    return settings.theme.has_value() && settings.theme.value().name() == "ubuntu-aubergine" &&
           settings.ui_language == core::DisplayLanguageChoice::english && settings.lsp &&
           settings.explorer && settings.scrolloff == 3 && settings.explorer_width == 320 &&
           settings.features ==
               std::vector<std::string>{"minimap", "indentguides", "list", "bracketcolors"} &&
           settings.lsp_commands.size() == 2 && settings.mapleader == "<Space>" &&
           settings.maps.size() == 1 && settings.autoindent &&
           settings.finder_preview == core::FinderPreview::right && settings.caret_motion &&
           settings.caret_motion_time == 200 && settings.caret_sparks &&
           settings.pane_resize_step == 12 && settings.pane_resize_step_vim &&
           settings.indent_guide_style == core::IndentGuideStyle::plain &&
           settings.indent_guide_color_count == 6 && !settings.indent_guide_highlight_current &&
           settings.indent_guide_width == 2 && !settings.list_eol && !settings.list_tab &&
           !settings.list_wide_space && settings.list_space == core::ListSpace::all;
}

void verify_released_v7_codec(Expect expect)
{
    const auto read = decode_settings(released_v7_settings, SettingsVersion::v7);
    expect(read && released_v7_values(read.value()),
           "the 1.3.0 settings.v7 is read with every value");
    expect(read && encode_settings(read.value()) == v8_as_v9(v7_as_v8(released_v7_settings)),
           "the 1.3.0 settings.v7 is written back as its bytes in the v9 form");
    verify_refused_keys(expect);
    verify_refused_values(expect);
    verify_versions_kept_apart(expect);
    verify_missing_keys(expect, read.value_or(core::default_editor_settings()));
}
} // namespace nenenib::tests::adapters
