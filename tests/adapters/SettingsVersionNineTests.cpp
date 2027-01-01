// settings.v9 の codec と置き場の試験（ADR 0170 の 2026-12-23 の追補・D185・#2457）。1.4.0 の v8 の
// 見本を 1.4.0 と同じ厳しさで読み、v9 の 2 つの鍵に既定（Tab の幅は 8・問いの答えは ask）を補って
// v9 の形で書き戻す。v9 の鍵の往復・欠けた鍵の既定・形の違いと 2 行目の拒否・v8 以前の拒否・版の
// 取り違え。置き場は v9 が無いときだけ v8 を読み、v8 を bytes のまま残し、壊れた v9 は v8
// へ戻らない。
#include "SettingsVersionNineTests.hpp"

#include "EditorSettings.hpp"
#include "SettingsCodec.hpp"
#include "SettingsFailure.hpp"
#include "SettingsReleasedEightTests.hpp"
#include "SettingsReleasedNineTests.hpp"
#include "SettingsReleasedSevenTests.hpp"
#include "SettingsVersion.hpp"
#include "VimKeysChoice.hpp"
#include "Win32FileAdapter.hpp"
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
using nenenib::core::VimKeysChoice;

constexpr std::array<std::string_view, 2> v9_keys{"tabstop", "vim_keys"};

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

// 既定でない 2 つの値の設定（lsp の行も持つ）。
EditorSettings changed_settings()
{
    auto settings = core::default_editor_settings();
    settings.indent.tab_stop = core::TabStop::of(4).value_or(core::TabStop::standard());
    settings.vim_keys = VimKeysChoice::windows;
    settings.lsp_commands = {{"cpp", "C:\\llvm\\clangd.exe"}};
    return settings;
}

// 1.4.0 の v8 と 1.3.0 の v7 を読むと v9 の既定（8 と ask）を補い、書くと v9 の形になる。v8 以前に
// v9 の鍵が在れば未知の鍵として拒む（v8 の読みは 1.4.0 と同じ厳しさ）。
void verify_older_written_as_v9(Expect expect)
{
    const auto eight = decode_settings(released_v8_settings, SettingsVersion::v8);
    const auto defaults = core::default_editor_settings();
    expect(eight && eight.value().indent.tab_stop.columns() == 8 &&
               eight.value().vim_keys == VimKeysChoice::ask &&
               defaults.indent.tab_stop.columns() == 8 && defaults.vim_keys == VimKeysChoice::ask,
           "the 1.4.0 v8 and the defaults take tabstop=8 and vim_keys=ask");
    expect(eight && encode_settings(eight.value()) == v8_as_v9(released_v8_settings),
           "the 1.4.0 v8 is written back in the v9 form with the v9 keys after clipboard");
    for (const auto line : {"tabstop=8\n", "tabstop=4\n", "vim_keys=ask\n", "vim_keys=windows\n"})
    {
        const auto refused =
            decode_settings(std::string(released_v8_settings) + line, SettingsVersion::v8);
        const auto older =
            decode_settings(std::string(released_v7_settings) + line, SettingsVersion::v7);
        expect(!refused && refused.error() == SettingsFailure::malformed && !older &&
                   older.error() == SettingsFailure::malformed,
               "a v8 or a v7 holding a v9 key is refused as an unknown key");
    }
    const auto nine = v8_as_v9(released_v8_settings);
    const auto as_v8 = decode_settings(nine, SettingsVersion::v8);
    const auto v8_as_nine = decode_settings(released_v8_settings, SettingsVersion::v9);
    expect(!as_v8 && as_v8.error() == SettingsFailure::unsupported_version && !v8_as_nine &&
               v8_as_nine.error() == SettingsFailure::unsupported_version,
           "a v9 is not read as v8 and a v8 is not read as v9");
    const auto read = decode_settings(nine, SettingsVersion::v9);
    expect(read && released_v8_values(read.value()) && encode_settings(read.value()) == nine,
           "the 1.4.0 values in the v9 form are read and written back as the same bytes");
}

// v9 の 2 つの鍵。並びは clipboard の後ろ・lsp の行の前。往復し、無ければ既定。
void verify_v9_round_trip(Expect expect)
{
    const auto settings = changed_settings();
    const auto bytes = encode_settings(settings);
    const auto read = decode_settings(bytes, SettingsVersion::v9);
    expect(read && core::same_settings(read.value(), settings) &&
               bytes.starts_with("version=9\n") &&
               bytes.find("\nclipboard=unnamed\ntabstop=4\nvim_keys=windows\nlsp.cpp.command=") !=
                   std::string::npos,
           "the v9 keys follow clipboard and round trip through v9");
    std::string bare = bytes;
    for (const auto key : v9_keys)
    {
        bare = without_key(bare, key);
    }
    const auto missing = decode_settings(bare, SettingsVersion::v9);
    expect(missing && missing.value().indent.tab_stop.columns() == 8 &&
               missing.value().vim_keys == VimKeysChoice::ask,
           "a v9 without the v9 keys takes tabstop=8 and vim_keys=ask");
    for (const auto &[key, value] :
         {std::pair{"tabstop", "1"}, std::pair{"tabstop", "9999"}, std::pair{"tabstop", "8"},
          std::pair{"vim_keys", "ask"}, std::pair{"vim_keys", "vim"},
          std::pair{"vim_keys", "windows"}})
    {
        const auto edge = decode_settings(with_value(bytes, key, value), SettingsVersion::v9);
        expect(edge.has_value() && encode_settings(edge.value()) == with_value(bytes, key, value),
               "the edge values of the v9 keys are read and written back");
    }
    // 状態は値を持って保存へ往復させるだけ: ほかの鍵を変えて書いても 2 つの値は残る。
    auto other = read.value_or(core::default_editor_settings());
    other.indent.shift_width = 2;
    const auto again = decode_settings(encode_settings(other), SettingsVersion::v9);
    expect(again && again.value().indent.tab_stop.columns() == 4 &&
               again.value().vim_keys == VimKeysChoice::windows,
           "changing another key keeps tabstop and vim_keys");
}

// 形の違う値と 2 行目は全体を拒む。
void verify_v9_refusals(Expect expect)
{
    const auto bytes = encode_settings(changed_settings());
    for (const auto &[key, value] :
         {std::pair{"tabstop", "0"}, std::pair{"tabstop", "-1"}, std::pair{"tabstop", "10000"},
          std::pair{"tabstop", "04"}, std::pair{"tabstop", ""}, std::pair{"tabstop", "8x"},
          std::pair{"tabstop", "+8"}, std::pair{"tabstop", "-0"}, std::pair{"vim_keys", ""},
          std::pair{"vim_keys", "Vim"}, std::pair{"vim_keys", "ASK"},
          std::pair{"vim_keys", "windows,vim"}, std::pair{"vim_keys", "on"}})
    {
        const auto broken = decode_settings(with_value(bytes, key, value), SettingsVersion::v9);
        expect(!broken && broken.error() == SettingsFailure::malformed,
               "a malformed v9 value is refused");
    }
    for (const auto key : v9_keys)
    {
        const auto start = bytes.find("\n" + std::string(key) + "=") + 1;
        const auto line = bytes.substr(start, bytes.find('\n', start) + 1 - start);
        expect(!decode_settings(bytes + line, SettingsVersion::v9),
               "a second line of a v9 key is refused");
    }
}
} // namespace

std::string v8_as_v9(std::string_view bytes)
{
    std::string nine(bytes);
    nine.replace(0, std::string_view{"version=8"}.size(), "version=9");
    const auto clipboard = nine.find("\nclipboard=");
    const auto end = nine.find('\n', clipboard + 1) + 1;
    nine.insert(end, v9_defaults);
    return nine;
}

void verify_settings_v9_codec(Expect expect)
{
    verify_older_written_as_v9(expect);
    verify_v9_round_trip(expect);
    verify_v9_refusals(expect);
    // 1.5.0 が書く v9 の見本（#2593・SettingsReleasedNineTests.cpp）。
    verify_released_v9_codec(expect);
}

void verify_settings_v9_files(Expect expect, Win32FileAdapter &files, const SettingsPaths &paths)
{
    const auto &nine = settings_path(paths, SettingsVersion::v9);
    const auto &eight = settings_path(paths, SettingsVersion::v8);
    expect(files.write(eight, released_v8_settings).has_value(),
           "prepare the 1.4.0 v8 without a v9");
    {
        Win32SettingsAdapter store(files, paths);
        const auto read = store.read().value_or(std::nullopt);
        const auto settings = read.value_or(core::default_editor_settings());
        expect(read.has_value() && released_v8_values(settings) &&
                   settings.indent.tab_stop.columns() == 8 &&
                   settings.vim_keys == VimKeysChoice::ask,
               "without a v9 the 1.4.0 v8 is read strictly with tabstop=8 and vim_keys=ask");
        expect(!files.read(nine, 4096).has_value(), "reading writes no v9");
        auto changed = settings;
        changed.indent.tab_stop = core::TabStop::of(2).value_or(core::TabStop::standard());
        changed.vim_keys = VimKeysChoice::vim;
        expect(store.write(changed).has_value(), "a settings change writes the v9");
        const auto current = files.read(nine, 4096);
        const auto older = files.read(eight, 4096);
        expect(current && current.value().view() == encode_settings(changed) && older &&
                   older.value().view() == released_v8_settings,
               "the change goes to v9 and the v8 stays byte for byte");
    }
    {
        Win32SettingsAdapter restarted(files, paths);
        const auto read = restarted.read().value_or(std::nullopt);
        expect(read.has_value() &&
                   read.value_or(core::default_editor_settings()).indent.tab_stop.columns() == 2 &&
                   read.value_or(core::default_editor_settings()).vim_keys == VimKeysChoice::vim,
               "a restart reads tabstop and vim_keys back from the v9");
    }
    expect(files.write(nine, "version=9\nbroken").has_value(), "break the v9");
    Win32SettingsAdapter broken(files, paths);
    const auto refused = broken.read();
    expect(!refused && refused.error() == SettingsFailure::malformed &&
               !broken.write(core::default_editor_settings()),
           "a broken v9 does not fall back to v8 and blocks saving");
    const auto older = files.read(eight, 4096);
    expect(older && older.value().view() == released_v8_settings,
           "the v8 under a broken v9 stays byte for byte");
}
} // namespace nenenib::tests::adapters
