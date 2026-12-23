// settings.v8 の codec と置き場の試験（ADR 0170 の 2026-12-09 の追補・#1991・#2232）。1.3.0 の
// v7 の見本を 1.3.0 と同じ厳しさで読み、v8 の 7 つの鍵に既定を補って（clipboard はオン）今の書く形
// （v9・#2457）で書き戻す。v8 の鍵の往復・欠けた鍵の既定・形の違いと 2 行目の拒否（今の書く形で
// 読む）・v7 以前の拒否。置き場は v9 と v8 が無いときだけ v7 を読み、v7 を bytes のまま残し、壊れた
// 今の版は v7 へ戻らない。
#include "SettingsVersionEightTests.hpp"

#include "EditorSettings.hpp"
#include "SettingsCodec.hpp"
#include "SettingsFailure.hpp"
#include "SettingsReleasedEightTests.hpp"
#include "SettingsReleasedSevenTests.hpp"
#include "SettingsReleasedSixTests.hpp"
#include "SettingsVersion.hpp"
#include "SettingsVersionNineTests.hpp"
#include "Win32SettingsAdapter.hpp"

#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::tests::adapters
{
namespace
{
using nenenib::adapters::win32::decode_settings;
using nenenib::adapters::win32::encode_settings;
using nenenib::adapters::win32::settings_path;
using nenenib::adapters::win32::SettingsPaths;
using nenenib::adapters::win32::SettingsVersion;
using nenenib::adapters::win32::Win32FileAdapter;
using nenenib::adapters::win32::Win32SettingsAdapter;
using nenenib::application::SettingsFailure;
using nenenib::core::EditorSettings;

constexpr std::array<std::string_view, 7> v8_keys{"shiftwidth",  "expandtab",   "shiftround",
                                                  "softtabstop", "smartindent", "whichwrap",
                                                  "clipboard"};

std::string with_value(std::string bytes, std::string_view key, std::string_view value)
{
    const auto start = bytes.find("\n" + std::string(key) + "=") + 1 + key.size() + 1;
    bytes.replace(start, bytes.find('\n', start) - start, value);
    return bytes;
}

std::string without_key(std::string bytes, std::string_view key)
{
    const auto start = bytes.find("\n" + std::string(key) + "=") + 1;
    bytes.erase(start, bytes.find('\n', start) + 1 - start);
    return bytes;
}

// 既定でない 7 つの値の設定。
EditorSettings changed_settings()
{
    auto settings = core::default_editor_settings();
    settings.indent.shift_width = 4;
    settings.indent.expand_tab = true;
    settings.indent.shift_round = true;
    settings.indent.soft_tab_stop = -1;
    settings.indent.smart_indent = true;
    settings.whichwrap = "b,s,<,>,[,]";
    settings.clipboard_unnamed = false;
    settings.lsp_commands = {{"cpp", "C:\\llvm\\clangd.exe"}};
    return settings;
}

// 1.3.0 の v7 と 1.2.0 の v6 を読むと v8 の既定（clipboard はオン）を補い、書くと v9 の形になる。
// v7 以前に v8 の鍵が在れば未知の鍵として拒む（v7 の読みは 1.3.0 と同じ厳しさ）。
void verify_older_written_as_v8(Expect expect)
{
    const auto seven = decode_settings(released_v7_settings, SettingsVersion::v7);
    const auto defaults = core::default_editor_settings();
    expect(seven && seven.value().clipboard_unnamed && seven.value().indent == defaults.indent &&
               seven.value().whichwrap == "b,s" && defaults.clipboard_unnamed &&
               defaults.indent.shift_width == 8 && !defaults.indent.expand_tab,
           "the 1.3.0 v7 takes sw=8, noet, ww=b,s and the clipboard sync on");
    expect(seven && encode_settings(seven.value()) == v8_as_v9(v7_as_v8(released_v7_settings)),
           "the 1.3.0 v7 is written back in the v9 form with the v8 keys after list_space");
    for (const auto key : v8_keys)
    {
        const auto line = std::string(key) + "=" +
                          (key == "clipboard" ? std::string("unnamed") : std::string("0")) + "\n";
        const auto refused =
            decode_settings(std::string(released_v7_settings) + line, SettingsVersion::v7);
        const auto older =
            decode_settings(std::string(released_v6_settings) + line, SettingsVersion::v6);
        expect(!refused && refused.error() == SettingsFailure::malformed && !older &&
                   older.error() == SettingsFailure::malformed,
               "a v7 or a v6 holding a v8 key is refused as an unknown key");
    }
    const auto eight = v7_as_v8(released_v7_settings);
    const auto as_v7 = decode_settings(eight, SettingsVersion::v7);
    const auto v7_as_eight = decode_settings(released_v7_settings, SettingsVersion::v8);
    expect(!as_v7 && as_v7.error() == SettingsFailure::unsupported_version && !v7_as_eight &&
               v7_as_eight.error() == SettingsFailure::unsupported_version,
           "a v8 is not read as v7 and a v7 is not read as v8");
}

// v8 の 7 つの鍵。並びは list_space の後ろ・v9 の鍵の前。今の書く形（v9）で往復し、無ければ既定。
void verify_v8_round_trip(Expect expect)
{
    const auto settings = changed_settings();
    const auto bytes = encode_settings(settings);
    const auto read = decode_settings(bytes, SettingsVersion::v9);
    expect(read && core::same_settings(read.value(), settings) &&
               bytes.find("\nlist_space=trail\nshiftwidth=4\nexpandtab=on\nshiftround=on\n"
                          "softtabstop=-1\nsmartindent=on\nwhichwrap=b,s,<,>,[,]\nclipboard=\n"
                          "tabstop=") != std::string::npos,
           "the v8 keys follow list_space and round trip through v9");
    std::string bare = bytes;
    for (const auto key : v8_keys)
    {
        bare = without_key(bare, key);
    }
    const auto missing = decode_settings(bare, SettingsVersion::v9);
    const auto defaults = core::default_editor_settings();
    expect(missing && missing.value().indent == defaults.indent &&
               missing.value().whichwrap == "b,s" && missing.value().clipboard_unnamed,
           "a v9 without the v8 keys takes the defaults");
    for (const auto &[key, value] :
         {std::pair{"shiftwidth", "2147483647"}, std::pair{"shiftwidth", "0"},
          std::pair{"softtabstop", "-2147483648"}, std::pair{"softtabstop", "2147483647"},
          std::pair{"whichwrap", ""}, std::pair{"whichwrap", "h,l,~"}})
    {
        expect(decode_settings(with_value(bytes, key, value), SettingsVersion::v9).has_value(),
               "the edge values of the v8 keys are read");
    }
}

// 形の違う値と 2 行目は全体を拒む。
void verify_v8_refusals(Expect expect)
{
    const auto bytes = encode_settings(changed_settings());
    for (const auto &[key, value] :
         {std::pair{"shiftwidth", "-1"}, std::pair{"shiftwidth", "2147483648"},
          std::pair{"shiftwidth", "04"}, std::pair{"shiftwidth", ""}, std::pair{"shiftwidth", "4x"},
          std::pair{"expandtab", "yes"}, std::pair{"expandtab", "On"}, std::pair{"shiftround", ""},
          std::pair{"softtabstop", "-0"}, std::pair{"softtabstop", "-2147483649"},
          std::pair{"softtabstop", "+4"}, std::pair{"smartindent", "1"},
          std::pair{"whichwrap", "b,z"}, std::pair{"clipboard", "unnamedplus"},
          std::pair{"clipboard", "on"}})
    {
        const auto broken = decode_settings(with_value(bytes, key, value), SettingsVersion::v9);
        expect(!broken && broken.error() == SettingsFailure::malformed,
               "a malformed v8 value is refused");
    }
    for (const auto key : v8_keys)
    {
        const auto start = bytes.find("\n" + std::string(key) + "=") + 1;
        const auto line = bytes.substr(start, bytes.find('\n', start) + 1 - start);
        expect(!decode_settings(bytes + line, SettingsVersion::v9),
               "a second line of a v8 key is refused");
    }
}
} // namespace

std::string v7_as_v8(std::string_view bytes)
{
    std::string eight(bytes);
    eight.replace(0, std::string_view{"version=7"}.size(), "version=8");
    const auto space = eight.find("\nlist_space=");
    const auto end = eight.find('\n', space + 1) + 1;
    eight.insert(end, v8_defaults);
    return eight;
}

void verify_settings_v8_codec(Expect expect)
{
    verify_older_written_as_v8(expect);
    verify_v8_round_trip(expect);
    verify_v8_refusals(expect);
    // 1.4.0 が書く v8 の見本（#2296・SettingsReleasedEightTests.cpp）。
    verify_released_v8_codec(expect);
    // 1.4.0 の後の v9（#2457・SettingsVersionNineTests.cpp）。
    verify_settings_v9_codec(expect);
}

void verify_settings_v8_files(Expect expect, Win32FileAdapter &files, const SettingsPaths &paths)
{
    expect(files.write(settings_path(paths, SettingsVersion::v7), released_v7_settings).has_value(),
           "prepare the 1.3.0 v7 without a v9 and a v8");
    {
        Win32SettingsAdapter store(files, paths);
        const auto read = store.read().value_or(std::nullopt);
        expect(read.has_value() &&
                   released_v7_values(read.value_or(core::default_editor_settings())) &&
                   read.value_or(core::default_editor_settings()).clipboard_unnamed,
               "without a v8 the 1.3.0 v7 is read strictly with the clipboard sync on");
        expect(!files.read(settings_path(paths, SettingsVersion::v9), 4096).has_value() &&
                   !files.read(settings_path(paths, SettingsVersion::v8), 4096).has_value(),
               "reading writes no v9 and no v8");
        auto changed = read.value_or(core::default_editor_settings());
        changed.indent.shift_width = 4;
        changed.indent.expand_tab = true;
        expect(store.write(changed).has_value(), "a settings change writes the v9");
        const auto current = files.read(settings_path(paths, SettingsVersion::v9), 4096);
        const auto published = files.read(settings_path(paths, SettingsVersion::v7), 4096);
        expect(current && current.value().view() == encode_settings(changed) && published &&
                   published.value().view() == released_v7_settings,
               "the change goes to v9 and the v7 stays byte for byte");
    }
    expect(files.write(settings_path(paths, SettingsVersion::v9), "version=9\nbroken").has_value(),
           "break the v9");
    Win32SettingsAdapter broken(files, paths);
    const auto refused = broken.read();
    expect(!refused && refused.error() == SettingsFailure::malformed &&
               !broken.write(core::default_editor_settings()),
           "a broken v9 does not fall back to v7 and blocks saving");
    const auto published = files.read(settings_path(paths, SettingsVersion::v7), 4096);
    expect(published && published.value().view() == released_v7_settings,
           "the v7 under a broken v9 stays byte for byte");
}

// v8 が無く、1.3.0 から上げる人の v7 が壊れている（`version=7` の後ろが読めない・v7 に v8 の鍵が
// ある）とき、v6 へ戻らず、v8 を作らず、保存を断り、v7 と v6 の bytes を残す（レビュー m3・段 A
// の前に SettingsVersionSevenTests が縛っていた道）。
void verify_settings_v8_broken_v7(Expect expect, Win32FileAdapter &files,
                                  const SettingsPaths &paths)
{
    expect(files.write(settings_path(paths, SettingsVersion::v6), released_v6_settings).has_value(),
           "prepare the 1.2.0 v6 under the v7");
    for (const std::string &broken :
         {std::string{"version=7\nbroken"}, std::string(released_v7_settings) + "clipboard=\n"})
    {
        expect(files.write(settings_path(paths, SettingsVersion::v7), broken).has_value(),
               "prepare a broken v7");
        Win32SettingsAdapter store(files, paths);
        const auto refused = store.read();
        expect(!refused && refused.error() == SettingsFailure::malformed &&
                   !store.write(core::default_editor_settings()),
               "a broken v7 without a v8 does not fall back to v6 and blocks saving");
        const auto published = files.read(settings_path(paths, SettingsVersion::v7), 4096);
        const auto delivered = files.read(settings_path(paths, SettingsVersion::v6), 4096);
        expect(!files.read(settings_path(paths, SettingsVersion::v9), 4096).has_value() &&
                   !files.read(settings_path(paths, SettingsVersion::v8), 4096).has_value() &&
                   published && published.value().view() == broken && delivered &&
                   delivered.value().view() == released_v6_settings,
               "no v9 or v8 is made and the broken v7 and the v6 stay byte for byte");
    }
}
} // namespace nenenib::tests::adapters
