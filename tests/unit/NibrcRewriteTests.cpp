// `.nibrc` の書き直し nibrc_rewritten（#2326・ADR 0206 の決定 8・D173）の契約と性質。scope
// `--nibrc` の verify_nibrc_scope が呼ぶ。性質は「書き直した本文を after の上にもう一度重ねると
// after になり、書き直した引数の外はバイト単位で同じ」。
#include "Appearance.hpp"
#include "EditorSettings.hpp"
#include "ExWindowState.hpp"
#include "FilePath.hpp"
#include "FinderPreview.hpp"
#include "FontFamilies.hpp"
#include "FontSize.hpp"
#include "Nibrc.hpp"
#include "NibrcLines.hpp"
#include "NibrcRewrite.hpp"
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
    return core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window()).bytes;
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
            core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window()).bytes;
        const bool again = core::same_settings(overlaid(written, after), after);
        if (!again || !kept_outside(bytes, written))
        {
            ++failures;
        }
    }
    expect(failures == 0, "rewrite property: after の上に重ねると after・行の外はそのまま");
}

// bytes を重ねた設定に command（map の命令）を打った後の書き直し。
[[nodiscard]] core::NibrcRewrite remapped(std::string_view bytes, std::string_view command)
{
    const core::EditorSettings before = overlaid(bytes, core::default_editor_settings());
    return core::nibrc_rewritten(bytes, core::NibrcChange{before, overlaid(command, before)},
                                 dark_window());
}

void verify_rewrite_maps()
{
    expect(remapped("nmap  jj   x\n", "nmap jj dd").bytes == "nmap  jj   dd\n",
           "rewrite map: 右辺だけを替え、綴りと空白はそのまま");
    expect(remapped("nn <Leader>w x\n", "nmap <leader>w dd").bytes == "nmap <Leader>w dd\n",
           "rewrite map: noremap の別が変われば命令の名前も替える");
    expect(remapped("nmap jj x\nnmap jj y\n", "nmap jj dd").bytes == "nmap jj x\nnmap jj dd\n",
           "rewrite map: 最後に決めている行だけ");
    expect(remapped("xmap jj x\n", "vmap jj dd").bytes == "xmap jj dd\n",
           "rewrite map: `v` と `x` は同じ VISUAL");
    expect(remapped("nmap jj x\nvmap jj y\n", "map jj dd").bytes == "nmap jj dd\nvmap jj dd\n",
           "rewrite map: 1 つの命令が決める行は全部");
    expect(remapped("nunmap jj\n", "nmap jj dd").bytes == "nmap jj dd\n",
           "rewrite map: 外す行は足す行に");
    const auto part = remapped("\" a\nmap jj x\n", "nmap jj dd");
    expect(part.bytes == "\" a\nmap jj x\n" && part.kept == 2 && part.rewritten == 0,
           "rewrite map: 行の受け持つモードの一部だけの変更は書かず、行を知らせる");
    expect(remapped("nmap kk x\n", "nmap jj dd").kept == 0, "rewrite map: 行が無ければ何もしない");
    for (const std::string_view leader :
         {"','", "'\"'", "\"'\"", "'\\'", "'<'", "\"\\<Space>\"", "\"\\<C-a>\""})
    {
        const std::string command = "let mapleader=" + std::string(leader);
        const auto written = remapped("let mapleader = 'z'\n", command).bytes;
        expect(overlaid(written, core::default_editor_settings()).mapleader ==
                   overlaid(command, core::default_editor_settings()).mapleader,
               "rewrite map: mapleader は読み戻して同じ鍵");
    }
}

// 書けない値は書かずに行を知らせる・字体の行は決めている物だけ・長い経路を切り詰めて書かない。
void verify_rewrite_kept()
{
    const auto rewrite = [](std::string_view bytes, const auto &change)
    {
        const core::EditorSettings before = overlaid(bytes, core::default_editor_settings());
        core::EditorSettings after = before;
        change(after);
        return core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window());
    };
    const auto system = rewrite("set so=3\ncolorscheme desert\n",
                                [](auto &after)
                                {
                                    after.theme.reset();
                                    after.scrolloff = 4;
                                });
    expect(system.bytes == "set so=4\ncolorscheme desert\n" && system.kept == 2 &&
               system.rewritten == 1,
           "rewrite: 配色を Windows に合わせる値は行に書けないので残して知らせる");
    const auto font = rewrite("set gfn=Cascadia Mono:h12\n", [](auto &after)
                              { after.font_size = core::FontSize::parse("14").value(); });
    expect(font.bytes == "set gfn=Cascadia Mono:h14\n" && font.kept == 0,
           "rewrite: 空白入りの字体の名前");
    // 大きさは前の行が決めていて、後の行は名前だけ（字体の一覧に在る名前なので誤りの行ではない）。
    core::ExWindowState listed = dark_window();
    listed.fonts = core::FontFamilies::from({"Consolas", "Cascadia Mono"});
    const std::string_view named = "set gfn=Consolas:h12\nset gfn=Cascadia Mono\n";
    const auto named_overlay = core::nibrc_overlay(named, core::default_editor_settings(), listed);
    core::EditorSettings larger = named_overlay.settings;
    larger.font_size = core::FontSize::parse("14").value();
    const auto parts =
        core::nibrc_rewritten(named, core::NibrcChange{named_overlay.settings, larger}, listed);
    expect(named_overlay.settings.font_family.text() == "Cascadia Mono" &&
               parts.bytes == "set gfn=Consolas:h14\nset gfn=Cascadia Mono\n" && parts.kept == 0,
           "rewrite: 名前だけの後の行は、大きさを決めている前の行を隠さない");
    // 区切りの `:` は残す（#2487 の再レビュー L5）。
    const auto colon = rewrite("set so:3 gfn:Consolas:h12\n",
                               [](auto &after)
                               {
                                   after.scrolloff = 9;
                                   after.font_size = core::FontSize::parse("14").value();
                               });
    expect(colon.bytes == "set so:9 gfn:Consolas:h14\n" && colon.kept == 0,
           "review L5: 値の区切りの `:` をそのまま残す");
    // 既定へ戻す `gfn&` は名前と大きさの両方を決めている。
    const auto reset = rewrite("set gfn&\n", [](auto &after)
                               { after.font_size = core::FontSize::parse("14").value(); });
    expect(reset.bytes.starts_with("set gfn=") && reset.bytes.ends_with(":h14\n"),
           "rewrite: gfn& の行は名前と大きさを書く");
    const std::string folder = "C:\\" + std::string(300, 'a');
    const auto root = rewrite("set root=C:\\work\n", [&folder](auto &after)
                              { after.root = core::FilePath::parse(folder).value(); });
    // 頭の 256 バイトが同じ長い経路どうしも別の値（#2487 のレビュー L2）。
    const auto longer = rewrite("set root=" + folder + "\\one\n", [&folder](auto &after)
                                { after.root = core::FilePath::parse(folder + "\\two").value(); });
    expect(longer.bytes == "set root=" + folder + "\\two\n" && longer.kept == 0,
           "rewrite: 長い経路は切った字でなく元の値で比べる");
    expect(root.bytes.find("\xE2\x80\xA6") == std::string::npos &&
               (root.kept == 1 || root.bytes == "set root=" + folder + "\n"),
           "rewrite: 知らせの字で切り詰めた経路を書かない");
}
} // namespace

void verify_nibrc_rewrite_contracts()
{
    verify_rewrite_maps();
    verify_rewrite_kept();
    verify_rewrite_spellings();
    verify_rewrite_keeps();
    verify_rewrite_property();
}
} // namespace nenenib::tests
