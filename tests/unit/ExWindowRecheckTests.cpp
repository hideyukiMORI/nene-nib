// `:set` の option が窓を決め直すか（#1524・レビュー V-1553 の L2）の単体テスト。scope
// `--ex-settings` の verify_ex_settings が呼ぶ（ExSettingsTests.cpp が CNF-014 の 3,000
// 行に届いたので #2366 で分けた）。
#include "Appearance.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "Scopes.hpp"
#include "TestSupport.hpp"

#include <array>
#include <string_view>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using nenenib::core::Appearance;

[[nodiscard]] bool ex_result_has(std::string_view text, auto field)
{
    const auto result = core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
    return result.has_value() && field(result.value());
}

// Ex の候補にある `set …` の option は、全部が「決め直す」か「決め直さない」のどちらかに分類されて
// いる（レビュー V-1553 の L2）。option を候補に足して分類を書き忘れると落ちる。分類は Vim 9.1 の
// optiondefs.h の旗（`P_RWIN` `P_RALL` が決め直す・ADR 0019 の #1524 の追補の決定 2 の表）。値まで
// 書いた候補（`set wrap` `set display=grid` など）は評価した答えの `rechecks_window` が分類と同じ。
constexpr std::array<std::string_view, 4> window_rechecking_options{"wrap", "relativenumber",
                                                                    "hlsearch", "scrolloff"};
constexpr std::array<std::string_view, 64> window_keeping_options{"fontsize",
                                                                  "guifont",
                                                                  "incsearch",
                                                                  "guide",
                                                                  "display",
                                                                  "filetype",
                                                                  "ft",
                                                                  "clipboard",
                                                                  "explorer",
                                                                  "root",
                                                                  "lsp",
                                                                  "ignorecase",
                                                                  "smartcase",
                                                                  "minimap",
                                                                  "language",
                                                                  "wrapscan",
                                                                  "joinspaces",
                                                                  "autoindent",
                                                                  "finderpreview",
                                                                  "caretmotion",
                                                                  "caretmotiontime",
                                                                  "caretsparks",
                                                                  "paneresizestep",
                                                                  "paneresizestepvim",
                                                                  "indentguides",
                                                                  "indentguidestyle",
                                                                  "indentguidecolorcount",
                                                                  "indentguidehighlightcurrent",
                                                                  "indentguidewidth",
                                                                  "list",
                                                                  "listeol",
                                                                  "listtab",
                                                                  "listwidespace",
                                                                  "listspace",
                                                                  "bracketcolors",
                                                                  "ghosttext",
                                                                  "idleplay",
                                                                  "idleplay_ink",
                                                                  "idleplay_pen",
                                                                  "idleplay_unravel",
                                                                  "dragdrop",
                                                                  "snippets",
                                                                  "quicksuggest",
                                                                  "quicksuggestvim",
                                                                  "snippettab",
                                                                  "snippettabvim",
                                                                  "autoimport",
                                                                  "autoread",
                                                                  "showcmd",
                                                                  "emmet",
                                                                  "emmettab",
                                                                  "emmetmarkdown",
                                                                  "emmetstrict",
                                                                  "emmetfirst",
                                                                  "closetag",
                                                                  "emmetjsx",
                                                                  "emmetvue",
                                                                  "emmetsvelte",
                                                                  "shiftwidth",
                                                                  "expandtab",
                                                                  "shiftround",
                                                                  "smartindent",
                                                                  "whichwrap",
                                                                  "restorewindow"};

[[nodiscard]] bool listed_in(const auto &rows, std::string_view name)
{
    for (const std::string_view row : rows)
    {
        if (row == name)
        {
            return true;
        }
    }
    return false;
}

void verify_ex_window_recheck_closed()
{
    const auto settings = core::default_editor_settings();
    const auto classified = [](std::string_view name)
    {
        return listed_in(window_rechecking_options, name) ||
               listed_in(window_keeping_options, name);
    };
    for (const auto &candidate : core::ex_command_candidates())
    {
        const std::string_view text = candidate;
        if (!text.starts_with("set "))
        {
            continue;
        }
        const std::string_view option = text.substr(4);
        std::string_view name = option.substr(0, option.find('='));
        if (!classified(name) && name.starts_with("no"))
        {
            name = name.substr(2);
        }
        expect(classified(name),
               "every :set option among the Ex candidates is classified for the window re-check");
        if (option.ends_with('='))
        {
            continue;
        }
        const auto result = core::evaluate_ex(text, settings, Appearance::dark);
        const bool rechecks = result.has_value() && result.value().rechecks_window;
        expect(rechecks == listed_in(window_rechecking_options, name),
               "a :set candidate re-checks the window exactly when its option is classified so");
    }
}

} // namespace

// Vim が窓を決め直す option の表（#1524・ADR 0019 の #1524 の追補）。値を置く形だけが真で、同じ
// 値の置き直しも真、問いと窓の旗を持たない option と Vim に無い option は偽（Vim 9.1 の実測）。
void verify_ex_window_recheck()
{
    const auto rechecks = [](const core::ExResult &r) { return r.rechecks_window; };
    for (const auto text : {"set wrap", "set nowrap", "set rnu", "set nornu", "set relativenumber",
                            "set norelativenumber", "set hlsearch", "set nohlsearch", "set so=0",
                            "set so=3", "set scrolloff=2"})
    {
        expect(ex_result_has(text, rechecks), "a P_RWIN / P_RALL option re-checks the window");
    }
    // 反転と既定値（#1525）も値を置くので、書き換えた後の名前で決め直す（Vim の do_set は `!` `inv`
    // `&` でも check_redraw を通る・まとめ枝 #1563 で #1524 と #1525 を重ねた形）。
    for (const auto text : {"set so&", "set hls!", "set invwrap", "set rnu&", "set nornu!"})
    {
        expect(ex_result_has(text, rechecks),
               "a toggled or reset P_RWIN / P_RALL option re-checks the window");
    }
    for (const auto text : {"set ic!", "set is&", "set invguide"})
    {
        const auto result =
            core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
        expect(result.has_value() && !result.value().rechecks_window,
               "a toggled or reset option without a window flag does not re-check the window");
    }
    for (const auto text :
         {"set rnu?", "set so", "set so?", "set scrolloff", "set ic", "set noic", "set scs",
          "set incsearch", "set noincsearch", "set guide", "set minimap", "set explorer",
          "set fontsize=12", "set clipboard=", "set ft=c", "set ff=unix", "noh", "syntax off"})
    {
        const auto result =
            core::evaluate_ex(text, core::default_editor_settings(), Appearance::dark);
        expect(result.has_value() && !result.value().rechecks_window,
               "a query or an option without a window flag does not re-check the window");
    }
    verify_ex_window_recheck_closed();
}

} // namespace nenenib::tests
