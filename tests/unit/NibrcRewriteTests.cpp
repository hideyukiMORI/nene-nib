// `.nibrc` の書き直し nibrc_rewritten（#2326・ADR 0206 の決定 8・D173）の契約と性質。scope
// `--nibrc` の verify_nibrc_scope が呼ぶ。性質は「書き直した本文を after の上にもう一度重ねると
// after になり、書き直した引数の外はバイト単位で同じ」。
#include "Appearance.hpp"
#include "EditorSettings.hpp"
#include "ExWindowState.hpp"
#include "FinderPreview.hpp"
#include "Nibrc.hpp"
#include "NibrcLines.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "ThemeCatalog.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;

[[nodiscard]] core::ExWindowState dark_window()
{
    return core::ExWindowState{core::Appearance::dark};
}

[[nodiscard]] core::EditorSettings overlaid(std::string_view bytes,
                                            const core::EditorSettings &base)
{
    return core::nibrc_overlay(bytes, base, dark_window()).settings;
}

// before（bytes を既定に重ねた値）を change で変えて書き直した本文。
template <typename Change>
[[nodiscard]] std::string rewritten(std::string_view bytes, Change change)
{
    const core::EditorSettings before = overlaid(bytes, core::default_editor_settings());
    core::EditorSettings after = before;
    change(after);
    return core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window());
}

[[nodiscard]] core::ThemeChoice builtin_theme(std::string_view name)
{
    const auto theme = core::ThemeCatalog::builtins().find(core::ThemeName::parse(name).value());
    return theme.value();
}

void verify_rewrite_spellings()
{
    expect(rewritten("set ts=8 sw=4\n", [](auto &after) { after.indent.shift_width = 2; }) ==
               "set ts=8 sw=2\n",
           "rewrite: その引数の字だけを替える");
    expect(rewritten("set so=5\n", [](auto &after) { after.scrolloff = 7; }) == "set so=7\n",
           "rewrite: 短い名前の綴りのまま値だけ");
    expect(rewritten("set nowrap\n", [](auto &after)
                     { after.wrapping = core::LineWrapping::wrap; }) == "set wrap\n",
           "rewrite: 真偽は name に");
    expect(rewritten("set ic\n", [](auto &after) { after.ignorecase = false; }) == "set noic\n",
           "rewrite: 真偽は noname に（短い名前のまま）");
    expect(rewritten("set ww+=h\n", [](auto &after) { after.whichwrap = "b,s"; }) == "set ww=b,s\n",
           "rewrite: 足し算の形は name=<全部> に");
    expect(rewritten("set fpv=off\n", [](auto &after)
                     { after.finder_preview = core::FinderPreview::right; }) == "set fpv=right\n",
           "rewrite: 値が off の名前の選択を真偽と取り違えない");
    expect(rewritten("set clipboard=\n", [](auto &after) { after.clipboard_unnamed = true; }) ==
               "set clipboard=unnamed\n",
           "rewrite: controller が答える値（clipboard）");
    expect(rewritten("set nolsp\n", [](auto &after) { after.lsp = true; }) == "set lsp\n",
           "rewrite: controller が答える値（lsp）");
    expect(rewritten("set language=en\n", [](auto &after)
                     { after.ui_language = core::DisplayLanguageChoice::japanese; }) ==
               "set language=ja\n",
           "rewrite: controller が答える値（language）");
    expect(rewritten("colorscheme desert\n", [](auto &after)
                     { after.theme = builtin_theme("morning"); }) == "colorscheme morning\n",
           "rewrite: `:colorscheme` の配色の名前");
}

void verify_rewrite_keeps()
{
    const std::string_view bytes = "\xEF\xBB\xBF\" コメント\r\n"
                                   "\r\n"
                                   "set so=3\r\n"
                                   "set bogus so=4\n"
                                   "# hash\n"
                                   "set so=5 ic\r\n"
                                   "nnoremap x dd";
    const std::string written = rewritten(bytes, [](auto &after) { after.scrolloff = 9; });
    expect(written == "\xEF\xBB\xBF\" コメント\r\n"
                      "\r\n"
                      "set so=3\r\n"
                      "set bogus so=4\n"
                      "# hash\n"
                      "set so=9 ic\r\n"
                      "nnoremap x dd",
           "rewrite: 最後の誤りの無い行だけ・BOM・改行・コメント・誤りの行はそのまま");
    expect(rewritten(bytes, [](auto &after) { after.relativenumber = true; }) == bytes,
           "rewrite: 行の無い値は足さない");
    expect(rewritten(bytes, [](auto &) {}) == bytes, "rewrite: 変わらなければ bytes のまま");
}

// 性質の試験の行（どれも絶対の形・足し算や反転の形は起動のたびに値が動くので入れない）。
constexpr std::array<std::string_view, 28> property_lines{
    "set so=2",           "set scrolloff=11", "set wrap",
    "set nowrap",         "set ic",           "set noignorecase",
    "set scs rnu",        "set sw=4",         "set shiftwidth=3 et",
    "set noet",           "set ww=b,s,h,l",   "set clipboard=unnamed",
    "set clipboard=",     "set lsp",          "set nolsp",
    "set language=en",    "set fpv=right",    "set ai",
    "colorscheme desert", "\" comment",       "",
    "set bogus",          "# hash",           "w",
    "set so=3 bogus ic",  "set so=2 \" note", "set\tsw=5\tnoet",
    "set ic sw+=2"};

// 決まった種の線形合同法（試験の決定性のため・時刻も乱数の源も読まない）。
[[nodiscard]] std::uint32_t next_random(std::uint32_t &seed) noexcept
{
    seed = seed * 1664525U + 1013904223U;
    return seed >> 8U;
}

[[nodiscard]] std::string generated_file(std::uint32_t &seed)
{
    std::string bytes = next_random(seed) % 4 == 0 ? "\xEF\xBB\xBF" : "";
    const std::uint32_t count = 1 + next_random(seed) % 10;
    for (std::uint32_t index = 0; index < count; ++index)
    {
        bytes += property_lines.at(next_random(seed) % property_lines.size());
        const bool last = index + 1 == count;
        constexpr std::array<std::string_view, 3> ends{"\n", "\r\n", ""};
        bytes += ends.at(next_random(seed) % (last ? 3U : 2U));
    }
    return bytes;
}

void changed(core::EditorSettings &after, std::uint32_t &seed)
{
    constexpr std::array<std::string_view, 3> wraps{"b,s", "b,s,h,l", "<,>"};
    constexpr std::array<std::string_view, 3> themes{"desert", "morning", "evening"};
    switch (next_random(seed) % 8)
    {
    case 0:
        after.scrolloff = next_random(seed) % 20;
        break;
    case 1:
        after.wrapping = after.wrapping == core::LineWrapping::wrap ? core::LineWrapping::no_wrap
                                                                    : core::LineWrapping::wrap;
        break;
    case 2:
        after.ignorecase = !after.ignorecase;
        break;
    case 3:
        after.indent.shift_width = 1 + next_random(seed) % 8;
        break;
    case 4:
        after.whichwrap = wraps.at(next_random(seed) % wraps.size());
        break;
    case 5:
        after.clipboard_unnamed = !after.clipboard_unnamed;
        break;
    case 6:
        after.lsp = !after.lsp;
        break;
    default:
        after.theme = builtin_theme(themes.at(next_random(seed) % themes.size()));
        break;
    }
}

// 誤りのある行の番号（書き直さない行）。
[[nodiscard]] std::vector<std::size_t> error_lines(std::string_view bytes)
{
    std::vector<std::size_t> lines;
    for (const auto &issue :
         core::nibrc_overlay(bytes, core::default_editor_settings(), dark_window()).issues)
    {
        if (issue.severity == core::DiagnosticSeverity::error)
        {
            lines.push_back(issue.line);
        }
    }
    return lines;
}

// 書き直した行の外（行の数・BOM・改行・誤りやコメントの行・誤りのある命令の行のほかの引数）が
// バイト単位で同じか。
[[nodiscard]] bool kept_outside(std::string_view bytes, std::string_view written)
{
    const auto errors = error_lines(bytes);
    const auto before = core::nibrc_lines(bytes);
    const auto after = core::nibrc_lines(written);
    if (before.bom != after.bom || before.lines.size() != after.lines.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < before.lines.size(); ++index)
    {
        const auto &was = before.lines[index];
        const auto &now = after.lines[index];
        const bool same_end = bytes.substr(was.end, was.next - was.end) ==
                              written.substr(now.end, now.next - now.end);
        const bool same_line = bytes.substr(was.begin, was.next - was.begin) ==
                               written.substr(now.begin, now.next - now.begin);
        const bool kept = was.kind != core::NibrcLineKind::command ||
                          std::ranges::find(errors, was.number) != errors.end();
        if (!same_end || (kept && !same_line))
        {
            return false;
        }
    }
    return true;
}

void verify_rewrite_property()
{
    std::uint32_t seed = 2326;
    std::size_t failures = 0;
    for (std::size_t trial = 0; trial < 300; ++trial)
    {
        const std::string bytes = generated_file(seed);
        const core::EditorSettings before = overlaid(bytes, core::default_editor_settings());
        core::EditorSettings after = before;
        const std::uint32_t changes = 1 + next_random(seed) % 3;
        for (std::uint32_t index = 0; index < changes; ++index)
        {
            changed(after, seed);
        }
        const std::string written =
            core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window());
        const bool again = core::same_settings(overlaid(written, after), after);
        if (!again || !kept_outside(bytes, written))
        {
            ++failures;
        }
    }
    expect(failures == 0, "rewrite property: after の上に重ねると after・行の外はそのまま");
}
} // namespace

void verify_nibrc_rewrite_contracts()
{
    verify_rewrite_spellings();
    verify_rewrite_keeps();
    verify_rewrite_property();
}
} // namespace nenenib::tests
