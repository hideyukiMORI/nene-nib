// 1.4.0 が書く settings.v8 の見本の試験（ADR 0170 の 2026-12-09 の追補・#2296）。見本を読むと全部の
// 値が戻り、書き戻すと v9 の形（v9 の 2 つの鍵の既定を足した形・2026-12-23 の追補・#2457）になり、
// 未知の鍵・形の違う値・同じ鍵の 2 行目は拒み、v7 とも v9 とも取り違えず、後から足した鍵の行を 1 つ
// 外すと既定を補う。ファイルに触れない。
#include "SettingsReleasedEightTests.hpp"

#include "DisplayLanguageChoice.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FinderPreview.hpp"
#include "IndentGuideStyle.hpp"
#include "ListSpace.hpp"
#include "SettingsCodec.hpp"
#include "SettingsFailure.hpp"
#include "SettingsReleasedSevenTests.hpp"
#include "SettingsVersion.hpp"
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

// 外す後から足した鍵（v6 の 9 つ・v7 の 4 つ・v8 の 7 つ）と、その欄だけを既定に戻す関数。
using Reset = void (*)(EditorSettings &settings);
using MissingKey = std::pair<std::string_view, Reset>;

constexpr std::array<MissingKey, 20> later_keys{{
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
}};

// 未知の鍵（v9 で足した `tabstop` `vim_keys` と、まだ無い `textwidth` を含む）と、v6 で足した鍵の
// 公開前の古い名前は全体を拒む（v8 の読みは 1.4.0 と同じ厳しさ・#2457）。
void verify_refused_keys(Expect expect)
{
    for (const auto extra :
         {"later_key=1\n", "tabstop=4\n", "tabstop=8\n", "vim_keys=ask\n", "vim_keys=vim\n",
          "textwidth=80\n", "list=on\n", "indent_guide_colors=6\n", "indent_guide_active=off\n"})
    {
        const auto refused =
            decode_settings(std::string(released_v8_settings) + extra, SettingsVersion::v8);
        expect(!refused && refused.error() == SettingsFailure::malformed,
               "the 1.4.0 v8 with an unknown or old key is refused");
    }
}

// 凍った v8 の値の形の厳しさ。v8 で足した 7 つの鍵の形の違う値と、後から足した鍵の 2 行目は、
// 1.4.0 と同じく全体を拒む（後の版が共用の読みを緩めたらここで落ちる）。
void verify_refused_values(Expect expect)
{
    for (const auto &[key, value] :
         {std::pair{"shiftwidth", "-1"}, std::pair{"shiftwidth", "04"}, std::pair{"shiftwidth", ""},
          std::pair{"shiftwidth", "4x"}, std::pair{"shiftwidth", "2147483648"},
          std::pair{"expandtab", "yes"}, std::pair{"expandtab", "On"}, std::pair{"expandtab", ""},
          std::pair{"shiftround", "1"}, std::pair{"softtabstop", "-0"},
          std::pair{"softtabstop", "+4"}, std::pair{"softtabstop", ""},
          std::pair{"smartindent", "Off"}, std::pair{"whichwrap", "b,z"},
          std::pair{"clipboard", "unnamedplus"}, std::pair{"clipboard", "on"},
          std::pair{"clipboard", "Unnamed"}})
    {
        const auto broken =
            decode_settings(with_value(released_v8_settings, key, value), SettingsVersion::v8);
        expect(!broken && broken.error() == SettingsFailure::malformed,
               "the frozen v8 refuses a malformed value of a v8 key");
    }
    for (const auto &[key, _] : later_keys)
    {
        // 見本の同じ行（正しい値）をもう 1 行足す。
        const std::string_view sample = released_v8_settings;
        const auto start = sample.find("\n" + std::string(key) + "=") + 1;
        const auto line = sample.substr(start, sample.find('\n', start) + 1 - start);
        const auto twice =
            decode_settings(std::string(sample) + std::string(line), SettingsVersion::v8);
        expect(!twice && twice.error() == SettingsFailure::malformed,
               "the frozen v8 refuses a second line of a later key");
    }
}

// 版の取り違え: 1.4.0 の v8 を v7 としても v9 としても読まず、1.3.0 の v7 と v9 を v8
// として読まない （#2457）。
void verify_versions_kept_apart(Expect expect)
{
    const auto as_v7 = decode_settings(released_v8_settings, SettingsVersion::v7);
    const auto v7_as_v8 = decode_settings(released_v7_settings, SettingsVersion::v8);
    expect(!as_v7 && as_v7.error() == SettingsFailure::unsupported_version && !v7_as_v8 &&
               v7_as_v8.error() == SettingsFailure::unsupported_version,
           "the 1.4.0 v8 is not read as v7 and the 1.3.0 v7 is not read as v8");
    const auto as_v9 = decode_settings(released_v8_settings, SettingsVersion::v9);
    const auto v9_as_v8 = decode_settings(v8_as_v9(released_v8_settings), SettingsVersion::v8);
    expect(!as_v9 && as_v9.error() == SettingsFailure::unsupported_version && !v9_as_v8 &&
               v9_as_v8.error() == SettingsFailure::unsupported_version,
           "the 1.4.0 v8 is not read as v9 and a v9 is not read as v8");
}

// 後から足した 20 の鍵の行をどれか 1 つ外すと、その欄だけが既定になり、ほかの値は見本のまま。
void verify_missing_keys(Expect expect, const EditorSettings &released)
{
    for (const auto &[key, reset] : later_keys)
    {
        const auto read =
            decode_settings(without_key(released_v8_settings, key), SettingsVersion::v8);
        auto wanted = released;
        reset(wanted);
        expect(read && core::same_settings(read.value(), wanted),
               "a 1.4.0 v8 without one later key takes that default and keeps the rest");
    }
}
// Emmet の `features=` の名前（#2366）。名前を持たない 1.4.0 の v8 は表の既定（emmet と emmettab が
// オン・ほかはオフ）で読み、切った・入れた名前は版を上げずに `features=` の行で往復する（D91）。
void verify_emmet_names(Expect expect, const EditorSettings &released)
{
    using core::EditorFeature;
    expect(core::feature_enabled(released, EditorFeature::emmet) &&
               core::feature_enabled(released, EditorFeature::emmet_tab) &&
               !core::feature_enabled(released, EditorFeature::emmet_markdown) &&
               !core::feature_enabled(released, EditorFeature::emmet_strict) &&
               !core::feature_enabled(released, EditorFeature::emmet_first),
           "a 1.4.0 v8 without the Emmet names reads their defaults");
    EditorSettings chosen = core::feature_set(released, EditorFeature::emmet, false);
    chosen = core::feature_set(std::move(chosen), EditorFeature::emmet_strict, true);
    const std::string written = encode_settings(chosen);
    const auto back = decode_settings(written, SettingsVersion::v9);
    expect(written.find("no_emmet,emmetstrict") != std::string::npos && back &&
               core::same_settings(back.value(), chosen) &&
               !core::feature_enabled(back.value(), EditorFeature::emmet) &&
               core::feature_enabled(back.value(), EditorFeature::emmet_strict),
           "the Emmet names go through the features line without a new settings version");
}

// 閉じタグの `features=closetag`（#2419・ADR 0209 の決定 7）。名前を持たない 1.4.0 の v8 は既定（オ
// ン）で読み、切ったときだけ `no_closetag` を書いて版を上げずに往復する（D91）。
void verify_close_tag_name(Expect expect, const EditorSettings &released)
{
    using core::EditorFeature;
    const EditorSettings off = core::feature_set(released, EditorFeature::close_tag, false);
    const std::string written = encode_settings(off);
    const auto back = decode_settings(written, SettingsVersion::v9);
    expect(core::feature_enabled(released, EditorFeature::close_tag) &&
               encode_settings(released).find("closetag") == std::string::npos &&
               written.find("no_closetag") != std::string::npos && back &&
               core::same_settings(back.value(), off) &&
               !core::feature_enabled(back.value(), EditorFeature::close_tag),
           "closetag is on by default and no_closetag goes through the features line of v9");
}

// Emmet の鍵で広げる文書の `features=emmetjsx` `emmetvue` `emmetsvelte`（#2321 の段 2f・D177 の
// (3)）。名前を持たない 1.4.0 の v8 は表の既定（jsx はオフ・vue と svelte
// はオン）で読み、既定と違う ときだけ `emmetjsx` `no_emmetvue` `no_emmetsvelte`
// を書いて版を上げずに往復する（D91）。
void verify_emmet_language_names(Expect expect, const EditorSettings &released)
{
    using core::EditorFeature;
    EditorSettings changed = core::feature_set(released, EditorFeature::emmet_jsx, true);
    changed = core::feature_set(std::move(changed), EditorFeature::emmet_vue, false);
    changed = core::feature_set(std::move(changed), EditorFeature::emmet_svelte, false);
    const std::string kept = encode_settings(released);
    const std::string written = encode_settings(changed);
    const auto back = decode_settings(written, SettingsVersion::v8);
    expect(!core::feature_enabled(released, EditorFeature::emmet_jsx) &&
               core::feature_enabled(released, EditorFeature::emmet_vue) &&
               core::feature_enabled(released, EditorFeature::emmet_svelte) &&
               kept.find("emmetjsx") == std::string::npos &&
               kept.find("emmetvue") == std::string::npos &&
               kept.find("emmetsvelte") == std::string::npos &&
               written.find("emmetjsx") != std::string::npos &&
               written.find("no_emmetvue") != std::string::npos &&
               written.find("no_emmetsvelte") != std::string::npos && back &&
               core::same_settings(back.value(), changed),
           "the Emmet language names go through the features line of v8 with their defaults");
}

} // namespace

bool released_v8_values(const EditorSettings &settings)
{
    return settings.theme.has_value() && settings.theme.value().name() == "ubuntu-aubergine" &&
           settings.ui_language == core::DisplayLanguageChoice::english && settings.lsp &&
           settings.explorer && settings.scrolloff == 3 && settings.explorer_width == 320 &&
           settings.features ==
               std::vector<std::string>{"minimap",         "indentguides",    "list",
                                        "bracketcolors",   "no_ghosttext",    "no_idleplay",
                                        "no_idleplay_pen", "no_dragdrop",     "no_snippets",
                                        "no_quicksuggest", "quicksuggestvim", "no_snippettab",
                                        "snippettabvim",   "no_autoimport"} &&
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
           !settings.clipboard_unnamed;
}

void verify_released_v8_codec(Expect expect)
{
    const auto read = decode_settings(released_v8_settings, SettingsVersion::v8);
    expect(read && released_v8_values(read.value()),
           "the 1.4.0 settings.v8 is read with every value");
    expect(read && encode_settings(read.value()) == v8_as_v9(released_v8_settings),
           "the 1.4.0 settings.v8 is written back as its bytes in the v9 form");
    verify_refused_keys(expect);
    verify_refused_values(expect);
    verify_versions_kept_apart(expect);
    verify_missing_keys(expect, read.value_or(core::default_editor_settings()));
    verify_emmet_names(expect, read.value_or(core::default_editor_settings()));
    verify_close_tag_name(expect, read.value_or(core::default_editor_settings()));
    verify_emmet_language_names(expect, read.value_or(core::default_editor_settings()));
}
} // namespace nenenib::tests::adapters
