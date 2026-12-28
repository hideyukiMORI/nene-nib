// 候補に足した命令の名前（#2221）の単体テスト。scope `--ex-settings` の verify_ex_settings が呼ぶ
// （ExSettingsTests.cpp が CNF-014 の 3,000 行に届いたので分けた）。
#include "Appearance.hpp"
#include "AsciiCase.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandText.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "ExResult.hpp"
#include "InputLineView.hpp"
#include "OpenCommandPalette.hpp"
#include "Scopes.hpp"
#include "SubmitCommand.hpp"
#include "TestSupport.hpp"
#include "VimTestSupport.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
namespace app = nenenib::application;
using nenenib::core::Appearance;

// タブ・バッファ・分割・一覧の命令の名前（#2221）は候補の表に在り、面から選ぶと引数なしの形が
// そのまま実行される（評価が受け、差し込みではない）。
constexpr std::array<std::string_view, 27> named_commands{
    "tabedit",   "tabfirst", "tablast", "tabonly", "tabmove",  "bnext",    "bprevious",
    "bfirst",    "blast",    "bdelete", "enew",    "split",    "vsplit",   "new",
    "vnew",      "close",    "resize",  "grep",    "file",     "ascii",    "vertical resize",
    "registers", "jumps",    "changes", "pwd",     "messages", "checktime"};

void verify_ex_named_commands()
{
    for (const std::string_view name : named_commands)
    {
        expect(
            core::evaluate_ex(name, core::default_editor_settings(), Appearance::dark).has_value(),
            (std::string(name) + ": the bare name is a complete command (#2221)").c_str());
        expect(first_choice_is(name, name, core::CommandChoiceKind::execute),
               (std::string(name) + ": the palette lists it and runs it (#2221)").c_str());
    }
    // 前から在る候補は、短く打ったときの先頭のまま。`f` だけは Vim の `:f[ile]` と同じく `file`
    // （`files` を先に置くと、`file` を全部打っても `files` が先頭になる）。
    constexpr std::array<std::pair<std::string_view, std::string_view>, 8> kept{
        {{"t", "tabs"},
         {"b", "buffer"},
         {"e", "edit"},
         {"f", "file"},
         {"m", "marks"},
         {"n", "nohlsearch"},
         {"v", "version"},
         {"c", "colorscheme"}}};
    for (const auto &[typed, first] : kept)
    {
        expect(first_choice_is(typed, first, core::CommandChoiceKind::execute),
               (std::string(typed) + ": the first choice stays (#2221)").c_str());
    }
}

// 面の候補の列の命令の字。
[[nodiscard]] std::vector<std::string> palette_commands(std::string_view query)
{
    std::vector<std::string> commands;
    for (const auto &choice : choices_for(query))
    {
        commands.push_back(choice.command);
    }
    return commands;
}

// 列の中の named_commands の名前が、打った字を前方一致で持つ物の全部とちょうど同じか。
[[nodiscard]] bool names_match_by_prefix(std::string_view query)
{
    const auto commands = palette_commands(query);
    return std::ranges::all_of(named_commands,
                               [&commands, query](std::string_view name)
                               {
                                   const bool listed =
                                       std::ranges::find(commands, name) != commands.end();
                                   return listed == core::ascii_prefix_ignoring_case(name, query);
                               });
}

// 足した名前は面では前方一致のときだけ当たる（#2221 の独立レビュー m2）。部分列で当てると
// `:delete` の先頭が `bdelete` になり、Enter でタブが閉じる。候補に出さない命令と、足した名前の
// 打ちかけの全部で確かめる。
void verify_named_commands_match_by_prefix()
{
    std::vector<std::string_view> words(named_commands.begin(), named_commands.end());
    for (const std::string_view word :
         {"delete", "move", "global", "sort", "substitute", "join", "read", "copy", "display",
          "right", "retab", "yank", "goto", "kanagawa", "scarlet", "BDELETE", "Split"})
    {
        words.push_back(word);
    }
    for (const std::string_view word : words)
    {
        for (std::size_t length = 1; length <= word.size(); ++length)
        {
            const std::string_view typed = word.substr(0, length);
            expect(names_match_by_prefix(typed),
                   (std::string(typed) + ": the new names match by prefix only (#2221)").c_str());
        }
    }
    for (const std::string_view absent : {"delete", "move", "global"})
    {
        expect(palette_commands(absent).empty(),
               (std::string(absent) + ": no candidate, so Enter does nothing (#2221)").c_str());
    }
    expect(!palette_commands("del").empty() && !palette_commands("sort").empty() &&
               palette_commands("kanagawa").front() == "colorscheme kanagawa",
           "the older candidates still match by subsequence (#2221)");
}

// 面の `:` で名前を打って確定した後の frame。
[[nodiscard]] app::EditorFrame palette_ran(app::EditorController &controller, std::string_view name)
{
    static_cast<void>(controller.apply_frame(app::OpenCommandPalette{}));
    static_cast<void>(controller.apply_frame(app::CommandText{":" + std::string(name)}));
    return controller.apply_frame(app::SubmitCommand{});
}

// 新しい名前の候補の確定は、Ex の入力行と同じ道で動く（#2221）。
void verify_palette_runs_named_commands()
{
    Editing editor;
    open_vim_document(editor, "one");
    auto &controller = editor.controller();
    const std::size_t tabs = controller.frame().tabs.size();
    expect(palette_ran(controller, "tabedit").tabs.size() == tabs + 1 &&
               palette_ran(controller, "enew").tabs.size() == tabs + 2,
           ":tabedit and :enew picked in the palette open tabs (#2221)");
    expect(palette_ran(controller, "bdelete").tabs.size() == tabs + 1,
           ":bdelete picked in the palette closes the tab (#2221)");
    const auto listed = palette_ran(controller, "registers");
    expect(listed.command_palette.has_value() &&
               listed.command_line.value_or(core::InputLineView{}).text == "\"",
           ":registers picked in the palette opens the register list (#2221)");
}

} // namespace

void verify_ex_command_names()
{
    verify_ex_named_commands();
    verify_named_commands_match_by_prefix();
    verify_palette_runs_named_commands();
}
} // namespace nenenib::tests
