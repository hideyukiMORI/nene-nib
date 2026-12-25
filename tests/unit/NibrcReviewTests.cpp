// `.nibrc` の段 1 のレビューの決め（#2326・ADR 0206 の追補 A〜D）の契約。scope `--nibrc` の
// verify_nibrc_scope が呼ぶ。動かす書き方の誤り（A）・変えられない値の行（B）・外す行（C）・
// 注釈と Tab（D）・今の option の表の全部の名前・問題の上限・命令の候補の全部の許しの表。
//
// Vim 9.1 の実測（`vim -u NONE -i NONE -N -n -es`・2026-12-17）: `set so=3 " x` と `set so=4"x`
// （値の途中の `"` から注釈）と `set noai" c` と `set ww=b,s"x`（ww=b,s）と `set<Tab>so=5<Tab>sw=2`
// と `set so=6<Tab>" c` と `set " only`（引数の無い `:set`）と `colorscheme blue" c` は通る。
// `set ww=b,s\"x` は E539（`\"` は値に残る）。`nnoremap x "_x` の右辺の `"` は注釈にならない。
#include "Appearance.hpp"
#include "EditorSettings.hpp"
#include "ExAnswerKind.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "ExWindowState.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
#include "NibrcOptions.hpp"
#include "NibrcProblemKind.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"
#include "ThemeCatalog.hpp"
#include "VimOptions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using core::NibrcProblemKind;

[[nodiscard]] core::ExWindowState dark_window()
{
    return core::ExWindowState{core::Appearance::dark};
}

[[nodiscard]] core::NibrcOverlay overlay_of(std::string_view bytes)
{
    return core::nibrc_overlay(bytes, core::default_editor_settings(), dark_window());
}

[[nodiscard]] std::optional<NibrcProblemKind> first_problem(std::string_view bytes)
{
    const auto overlay = overlay_of(bytes);
    if (overlay.issues.empty())
    {
        return std::nullopt;
    }
    return overlay.issues.front().problem.kind;
}

void verify_moving_values()
{
    constexpr std::array<std::string_view, 7> moving{
        "set sw+=2", "set sw-=1", "set so^=2", "set ai!", "set invai", "set noai!", "set so=3 ic!"};
    for (const std::string_view line : moving)
    {
        expect(first_problem(line) == NibrcProblemKind::moving_value,
               "review A: 今の値から動かす書き方は誤り");
    }
    constexpr std::array<std::string_view, 2> lists{"set ww+=h,l", "set ww^=<,>"};
    for (const std::string_view line : lists)
    {
        expect(!first_problem(line).has_value(), "review A: 2 回あてても同じ字の並びは通す");
    }
    expect(first_problem("set cb-=unnamed") != NibrcProblemKind::moving_value,
           "review A: 'clipboard' の `-=` は動かす書き方にしない（評価の答えのまま）");
    const auto overlay = overlay_of("set ww+=h\n");
    expect(overlay.settings.whichwrap == "b,s,h", "review A: 字の並びの `+=` を重ねる");
}

void verify_fixed_values()
{
    constexpr std::array<std::string_view, 4> fixed{"set magic", "set ts=8", "set tabstop=8",
                                                    "set magic so=3"};
    for (const std::string_view line : fixed)
    {
        expect(!first_problem(line).has_value(), "review B: 変えられない値の行は通す");
    }
    expect(overlay_of("set magic so=3").settings.scrolloff == 3,
           "review B: 同じ行のほかの引数は置く");
    expect(first_problem("set nomagic").has_value() && !first_problem("set ts=4").has_value() &&
               overlay_of("set ts=4").settings.indent.tab_stop.columns() == 4,
           "review B: magic の違う値は誤りのまま・tabstop は重ねる（#2463）");
    constexpr std::array<std::string_view, 4> questions{"set sw", "set so=3 so?", "set wrap?",
                                                        "set wrap so"};
    for (const std::string_view line : questions)
    {
        expect(first_problem(line) == NibrcProblemKind::question, "review B: 問いは誤り");
    }
}

void verify_removals()
{
    constexpr std::array<std::string_view, 4> removals{"unmap x", "nunmap n", "iunmap jk",
                                                       "vunmap <leader>w"};
    for (const std::string_view line : removals)
    {
        expect(!first_problem(line).has_value(), "review C: 割り当ての無い鍵を外す行は通す");
    }
    const auto overlay = overlay_of("nnoremap x dd\nnunmap x\n");
    expect(overlay.issues.empty() && overlay.settings.maps.empty(), "review C: 外す行を重ねる");
    const std::string_view bytes = "nmap nmap x\n";
    const auto squiggle = overlay_of(bytes);
    expect(!squiggle.issues.empty() && squiggle.issues.front().range.begin.value == 5,
           "review 4: 波線は命令の名前の字でなく引数の中");
}

void verify_comments_and_tabs()
{
    const auto overlay = overlay_of("set so=3 \" 注釈\n"
                                    "colorscheme desert \" 注釈\n"
                                    "set\tsw=2\tet\n"
                                    "set ic\t\" c\n"
                                    "nnoremap x \"_x\n");
    expect(overlay.issues.empty(), "review D: 行末の注釈と引数の間の Tab は通す");
    const auto &settings = overlay.settings;
    expect(settings.scrolloff == 3 && settings.theme.has_value() &&
               settings.theme.value().name() == "desert" && settings.indent.shift_width == 2 &&
               settings.indent.expand_tab && settings.ignorecase,
           "review D: 注釈の前の値を置く");
    expect(settings.maps.size() == 1 && settings.maps.front().rhs == "\"_x",
           "review D: map の右辺の `\"` は注釈でない");
    expect(overlay_of("set so=4\"x").settings.scrolloff == 4 &&
               overlay_of("set ww=b,s\"x").settings.whichwrap == "b,s",
           "review D: 値の途中の `\"` から注釈（Vim の実測）");
    expect(first_problem("set ww=b,s\\\"x").has_value(), "review D: `\\\"` は注釈にしない");
    const auto typed =
        core::evaluate_ex("set so=5 \" c", core::default_editor_settings(), dark_window());
    expect(typed && core::ex_settings_of(typed.value(), core::default_editor_settings())
                            .value_or(core::default_editor_settings())
                            .scrolloff == 5,
           "review D: `:` の行も同じ評価");
    const core::EditorSettings before = overlay_of("set so=3 \" 注釈\n").settings;
    core::EditorSettings after = before;
    after.scrolloff = 7;
    expect(
        core::nibrc_rewritten("set so=3 \" 注釈\n", core::NibrcChange{before, after}, dark_window())
                .bytes == "set so=7 \" 注釈\n",
        "review D: 書き直しは注釈のバイトを残す");
}

// 名前の今の答え `key=value`（既定の窓で問う・窓だけの値は動かない）。
[[nodiscard]] std::string asked(std::string_view name, const core::EditorSettings &settings)
{
    return core::detail::nibrc_asked_value(name, settings, dark_window(),
                                           core::ThemeCatalog::builtins())
        .value_or("");
}

// 問いの答え `key=value` を `.nibrc` の 1 つの引数にする（真偽は `key` か `nokey`）。
[[nodiscard]] std::string spelled(std::string_view answer)
{
    const std::string_view key = answer.substr(0, answer.find('='));
    const std::string_view value = core::detail::nibrc_value_part(answer);
    if (value == "on")
    {
        return std::string(key);
    }
    if (value == "off")
    {
        return "no" + std::string(key);
    }
    return std::string(answer);
}

// 名前の値を変える `:set` の行の候補（真偽は反転・数は ±1・ほかは候補の一覧の値）。
[[nodiscard]] std::vector<std::string> alternatives(std::string_view name, std::string_view value)
{
    std::vector<std::string> lines{"set no" + std::string(name), "set " + std::string(name)};
    const bool digits =
        !value.empty() && value.find_first_not_of("0123456789") == std::string_view::npos;
    if (digits)
    {
        const std::size_t number = std::stoul(std::string(value));
        lines.push_back("set " + std::string(name) + "=" + std::to_string(number + 1));
        lines.push_back("set " + std::string(name) + "=" + std::to_string(number - 1));
    }
    lines.emplace_back("set guifont=Consolas:h13");
    const std::string prefix = "set " + std::string(name) + "=";
    for (const std::string &candidate : core::ex_command_candidates())
    {
        if (candidate.starts_with(prefix) && candidate.size() > prefix.size())
        {
            lines.push_back(candidate);
        }
    }
    return lines;
}

// 名前の行を別の値へ書き直し、重ね直すと同じ値に戻るか（値の変わらない名前は試さない）。
[[nodiscard]] bool round_trips(std::string_view name, std::size_t &tried)
{
    const core::EditorSettings base = core::default_editor_settings();
    const std::string was = asked(name, base);
    const std::string bytes = "set " + spelled(was) + "\n";
    const core::EditorSettings before = overlay_of(bytes).settings;
    for (const std::string &line : alternatives(name, core::detail::nibrc_value_part(was)))
    {
        const core::EditorSettings after = overlay_of(line).settings;
        if (asked(name, after) == was || !overlay_of(line).issues.empty())
        {
            continue;
        }
        ++tried;
        const std::string written =
            core::nibrc_rewritten(bytes, core::NibrcChange{before, after}, dark_window()).bytes;
        return asked(name, overlay_of(written).settings) == asked(name, after);
    }
    return true;
}

void verify_every_option()
{
    bool known = true;
    bool returned = true;
    std::size_t tried = 0;
    for (const std::string &name : core::vim_option_suggestions())
    {
        const auto problem = first_problem("set " + name + "=@@@@");
        known = known && problem != NibrcProblemKind::unknown_option;
        returned = returned && round_trips(name, tried);
    }
    expect(known, "review 1: 表の全部の名前の値の誤りは知らない名前にしない");
    expect(returned, "review 1: 表の全部の名前で書き直しが往復する");
    expect(tried >= 30, "review 1: 往復を試した名前の数");
    const auto fonts = overlay_of("set fontsize=12\nset fontsize=13\nset fontsize=999\n");
    expect(fonts.issues.size() == 2 &&
               fonts.issues[0].problem.kind == NibrcProblemKind::overridden &&
               fonts.issues[1].problem.kind == NibrcProblemKind::invalid_value,
           "review 1: fontsize の警告と値の誤り");
}

void verify_issue_limit()
{
    std::string bytes;
    for (std::size_t index = 0; index < core::nibrc_issue_limit + 20; ++index)
    {
        bytes += "set wrp\n";
    }
    bytes += "set so=9\n";
    const auto overlay = overlay_of(bytes);
    expect(overlay.issues.size() == core::nibrc_issue_limit && overlay.dropped == 20,
           "review 2: 問題は上限まで持ち、超えた分を数える");
    expect(overlay.settings.scrolloff == 9, "review 2: 上限の後も正しい行を重ねる");
    expect(overlay.issues.back().problem.candidate == "wrap", "review 2: 候補は上限の中で引く");
}

// 許しの表で断る種類（命令・構文・文書ごとの値）か。
[[nodiscard]] bool hard_refusal(std::optional<NibrcProblemKind> kind) noexcept
{
    return kind == NibrcProblemKind::command || kind == NibrcProblemKind::syntax_command ||
           kind == NibrcProblemKind::document_value;
}

// 1 行の `.nibrc` の誤りの種類が、許しの表の断りと食い違わないか。
[[nodiscard]] bool agrees(std::string_view line)
{
    const auto problem = first_problem(line);
    const auto answer = core::evaluate_ex(line, core::default_editor_settings(), dark_window());
    if (!answer)
    {
        return problem.has_value();
    }
    const auto refusal = core::nibrc_refusal(core::ex_answer_kind(answer.value()));
    return hard_refusal(refusal) ? problem == refusal : !hard_refusal(problem);
}

// 命令の候補の全部を 1 行の `.nibrc` にして、許しの表の断りと誤りの種類が食い違わないか。
void verify_every_candidate()
{
    const auto candidates = core::ex_command_candidates();
    const auto mismatched = std::ranges::count_if(candidates, [](const std::string &candidate)
                                                  { return !agrees(candidate); });
    expect(mismatched == 0 && !candidates.empty(),
           "review 3: 命令の候補の全部で許しの表と誤りの種類が合う");
}
} // namespace

void verify_nibrc_review_contracts()
{
    verify_moving_values();
    verify_fixed_values();
    verify_removals();
    verify_comments_and_tabs();
    verify_every_option();
    verify_issue_limit();
    verify_every_candidate();
}
} // namespace nenenib::tests
