// scope `--showcmd` の単体テスト（#2356・D159・D170 の (4)(5)）。Vim の 'showcmd' の字の期待は
// Vim 9.1 の実測（`vim -u NONE -i NONE -N -n --not-a-term`・`set showcmd`・`feedkeys`
// の後に最下行を `screenstring()` で読む・D:/NeNeNib/temp/2356/showcmd_probe.py）を写した物。
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "GuideContext.hpp"
#include "MapRow.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimModeSet.hpp"
#include "VimShownCommand.hpp"
#include "VimSpecialKey.hpp"
#include "VimTestSupport.hpp"

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace application = nenenib::application;

// 本文・打った鍵（fixture の記法）・Vim 9.1 の最下行の showcmd の字。
using ShownCase = std::tuple<std::string_view, std::string_view, std::string_view>;

constexpr std::string_view two_lines = "abc def\nghi\n";

// 打ちかけの鍵（NORMAL）。完成した命令と Esc で消える。
constexpr std::array<ShownCase, 36> pending_cases{{
    {two_lines, "2d", "2d"},        {two_lines, "\"a2d", "\"a2d"},
    {two_lines, "2\"a3", "2\"a3"},  {two_lines, "\"a", "\"a"},
    {two_lines, "\"A", "\"A"},      {two_lines, "\"", "\""},
    {two_lines, "<C-w>", "^W"},     {two_lines, "2<C-w>", "2^W"},
    {two_lines, "2<C-w>3", "2^W3"}, {two_lines, "<C-w>3", "^W3"},
    {two_lines, "g", "g"},          {two_lines, "z", "z"},
    {two_lines, "[", "["},          {two_lines, "]", "]"},
    {two_lines, "q", "q"},          {two_lines, "@", "@"},
    {two_lines, "m", "m"},          {two_lines, "'", "'"},
    {two_lines, "`", "`"},          {two_lines, "r", "r"},
    {two_lines, "Z", "Z"},          {two_lines, "gr", "gr"},
    {two_lines, "df", "df"},        {two_lines, "di", "di"},
    {two_lines, "d2", "d2"},        {two_lines, "2y3", "2y3"},
    {two_lines, "g~", "g~"},        {two_lines, "gU", "gU"},
    {two_lines, ">", ">"},          {two_lines, "1234567890123", "4567890123"},
    {two_lines, "d<Esc>", ""},      {two_lines, "dfx", ""},
    {two_lines, "2dfx", ""},        {two_lines, "y\"", ""},
    {two_lines, "\"<C-a>", ""},     {two_lines, "vjd", ""},
}};

// VISUAL の大きさ（打ちかけの鍵があれば鍵が勝つ）。
constexpr std::array<ShownCase, 22> visual_cases{{
    {two_lines, "v", "1"},
    {two_lines, "vl", "2"},
    {two_lines, "vj", "2"},
    {two_lines, "V", "1"},
    {"ab\ncd\n", "Vj", "2"},
    {"ab\ncd\n", "vjk", "1"},
    {two_lines, "<C-v>", "1x1"},
    {two_lines, "<C-v>jl", "2x2"},
    {two_lines, "<C-v>j$", "2x4"},
    {two_lines, "<C-v>jl$", "2x4"},
    {"\tx\n\tx\n", "<C-v>j", "2x8"},
    {"\xe3\x81\x82\xe3\x81\x84\n\xe3\x81\x82\xe3\x81\x84\n", "<C-v>jl", "2x4"},
    {"\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\n", "v", "1-3"},
    {"\xe3\x81\x82\xe3\x81\x84\xe3\x81\x86\n", "vl", "2-6"},
    {"e\xcc\x81x\n", "vl", "2-4"},
    {"\xe3\x81\x82\xcc\x81"
     "b\n",
     "vl", "2-6"},
    {"ab\n", "v$", "3"},
    {"\n", "v$", "1"},
    {"\n", "v", "1"},
    {"abcd\n", "vl2", "2"},
    {"abcd\n", "vl\"a", "\"a"},
    {"abcd\n", "vi", "i"},
}};

void press(application::EditorController &controller, std::string_view keys)
{
    for (const auto &key : vim_keys_of(keys))
    {
        static_cast<void>(applied(controller, application::VimKeyPress{key}));
    }
}

[[nodiscard]] std::string shown_after(std::string_view text, std::string_view keys,
                                      SettingsReading reading = vim_fixture_reading())
{
    Editing editor(std::move(reading));
    open_vim_document(editor, std::string(text));
    press(editor.controller(), keys);
    return editor.controller().frame().shown_command;
}

void expect_cases(std::span<const ShownCase> cases)
{
    for (const auto &[text, keys, wanted] : cases)
    {
        const auto shown = shown_after(text, keys);
        expect(shown == wanted, ("showcmd after " + std::string(keys) + " is \"" + shown +
                                 "\", Vim shows \"" + std::string(wanted) + "\"")
                                    .c_str());
    }
}

// `map` の左辺の待ち（Vim は engine の待ちの後ろに待っている鍵を並べる・実測）。
void verify_map_pending()
{
    auto settings = core::default_editor_settings();
    settings.clipboard_unnamed = false;
    settings.maps = {
        core::MapRow{core::VimModeSet{true, false, false, false, false}, ",ab", "x", false},
        core::MapRow{core::VimModeSet{true, false, false, false, false}, "<Space>x", "x", false},
        core::MapRow{core::VimModeSet{true, false, false, false, false}, "<Up>x", "x", false}};
    const SettingsReading reading{settings};
    expect(shown_after(two_lines, "2,a", reading) == "2,a" &&
               shown_after(two_lines, "\"a,", reading) == "\"a," &&
               shown_after(two_lines, "<Space>", reading) == "<20>" &&
               shown_after(two_lines, "<Up>", reading) == "ku",
           "keys waiting for a map's left side follow the engine's keys as Vim writes them");
}

// 1 つの鍵の書き方（Vim の transchar）。
void verify_key_text()
{
    expect(core::vim_shown_key(core::VimKey{core::VimCharacter{U'\x17'}}) == "^W" &&
               core::vim_shown_key(core::VimKey{core::VimCharacter{U'\x7f'}}) == "^?" &&
               core::vim_shown_key(core::VimKey{core::VimCharacter{U' '}}) == "<20>" &&
               core::vim_shown_key(core::VimKey{core::VimCharacter{U'\x3042'}}) == "\xe3\x81\x82" &&
               core::vim_shown_key(core::VimKey{core::VimSpecialKey::escape}) == "^[" &&
               core::vim_shown_key(core::VimKey{core::VimSpecialKey::end}) == "@7",
           "a key is written like Vim's transchar");
}

// INSERT・通常モード・入力行・設定のオフでは出さない。字がある間は案内が引っ込む。
void verify_where_shown()
{
    expect(shown_after(two_lines, "i").empty() && shown_after(two_lines, "2:").empty(),
           "INSERT and the open input line show nothing");
    Editing editor(vim_fixture_reading());
    open_vim_document(editor, std::string(two_lines));
    auto &controller = editor.controller();
    press(controller, "2");
    expect(controller.frame().guide.context == core::GuideContext::hidden,
           "the guide steps aside while showcmd shows keys");
    press(controller, "<Esc>");
    expect(controller.frame().shown_command.empty() &&
               controller.frame().guide.context != core::GuideContext::hidden,
           "Esc clears showcmd and brings the guide back");
    static_cast<void>(run_ex(controller, "set nosc"));
    press(controller, "2d");
    expect(
        controller.frame().shown_command.empty() &&
            !core::feature_enabled(controller.frame().settings, core::EditorFeature::show_command),
        ":set nosc turns showcmd off and keeps it in features=");
    press(controller, "<Esc>");
    static_cast<void>(run_ex(controller, "set showcmd"));
    press(controller, "2d");
    expect(controller.frame().shown_command == "2d", ":set showcmd turns it back on");
    press(controller, "<Esc>");
    const auto asked = run_ex(controller, "set sc?");
    expect(asked.command_message.has_value() &&
               asked.command_message.value().text() == "showcmd=on",
           "the question answers the long name");
    expect(
        core::feature_enabled(core::default_editor_settings(), core::EditorFeature::show_command),
        "showcmd is on by default like Vim (D159)");
    Editing ordinary(vim_fixture_reading());
    open_vim_document(ordinary, std::string(two_lines));
    static_cast<void>(run_ex(ordinary.controller(), "set nosc"));
    expect(ordinary.controller().frame().settings.features.back() == "no_showcmd",
           "turning it off writes no_showcmd");
}
} // namespace

void verify_show_command_scope()
{
    expect_cases(pending_cases);
    expect_cases(visual_cases);
    verify_map_pending();
    verify_key_text();
    verify_where_shown();
}
} // namespace nenenib::tests
