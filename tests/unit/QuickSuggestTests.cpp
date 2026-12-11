// 契約 --completion-face の名前の打ち始めで開く面（Issue #2257・ADR 0200 の決定 7・8・段 2
// の受け入れ の筋）。要求は語の頭で 1 通（`triggerKind=Invoked`）・同じ語の続きで 0
// 通・コメントと文字列の中で 0 通・再生と `:normal!` と IME の確定で 0 通・スイッチがオフで 0
// 通・言語サーバーがオフで port に 触れない。面は trigger の自動の面と同じ形（選ばずに出す・Tab
// は先頭）で、答えが 0 件か打った語と 同じ綴りの 1 件だけなら出さない。替え玉
// ScriptedLanguageServer だけを使い、窓も使わない。
#include "CaretMotion.hpp"
#include "ColorSpan.hpp"
#include "Column.hpp"
#include "CommitText.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionView.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GhostTextSupport.hpp"
#include "InsertText.hpp"
#include "MoveCaret.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "QuickSuggest.hpp"
#include "Scopes.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "SyntaxRole.hpp"
#include "TestSupport.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "WorkCompleted.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;
using ghost::answered;
using ghost::capable;
using ghost::completion_method;
using ghost::pressed;
using ghost::text_of;
using ghost::typed;

constexpr std::string_view invoked = R"("context":{"triggerKind":1})";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
constexpr std::string_view word_trigger_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["b"]}}}})";

// 言語サーバーつきの設定。quick は通常モード（既定オン）、vim は Vim の INSERT（既定オフ）。
[[nodiscard]] SettingsReading quick_settings(bool quick, bool vim)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings = core::feature_set(std::move(settings), core::EditorFeature::quick_suggest, quick);
    settings = core::feature_set(std::move(settings), core::EditorFeature::quick_suggest_vim, vim);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

[[nodiscard]] std::size_t requests(Editing &editing)
{
    return editing.language_server().requests(completion_method).size();
}

[[nodiscard]] std::vector<std::string> rows(const app::EditorFrame &frame)
{
    std::vector<std::string> labels;
    if (frame.completion.has_value())
    {
        for (const auto &row : frame.completion.value().rows)
        {
            labels.push_back(row.label);
        }
    }
    return labels;
}

[[nodiscard]] bool contains(std::string_view text, std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

[[nodiscard]] std::string message(const app::EditorFrame &frame)
{
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : "";
}

[[nodiscard]] std::string last_sent(Editing &editing)
{
    return editing.language_server().sent().back();
}

[[nodiscard]] std::string vim_register(Editing &editing, char32_t name)
{
    const core::VimState &vim = editing.controller().vim_state();
    return vim.registers.registers.at(core::vim_register_index(name).value_or(0)).value().text;
}

// core: 語の頭から閾値の字数に届いたか（語の字は補完の接頭辞の 1 本）と、コメントと文字列の役割。
void verify_reached_rules()
{
    expect(core::quick_suggest_threshold == 1, "the threshold is the first character of a word");
    expect(core::quick_suggest_reached("a", true, "a") &&
               core::quick_suggest_reached("int x = b", false, "b") &&
               core::quick_suggest_reached("foo.b", false, "b") &&
               core::quick_suggest_reached("_", true, "_"),
           "the first word character after the start, a space or a dot reaches the threshold");
    expect(!core::quick_suggest_reached("ab", true, "b") &&
               !core::quick_suggest_reached("x a1", true, "1") &&
               !core::quick_suggest_reached("aaaaaaaa", false, "a"),
           "the second character and a word running to the window's head do not");
    expect(!core::quick_suggest_reached("x 1", true, "1") &&
               !core::quick_suggest_reached("x .", true, ".") &&
               !core::quick_suggest_reached("x ", true, " ") &&
               !core::quick_suggest_reached("x a", true, "") &&
               !core::quick_suggest_reached("x a", true, "b") &&
               !core::quick_suggest_reached("x a", true, " a"),
           "a digit, a non-word character, an empty or foreign typed text and text beyond the "
           "word do not");
    const std::array<core::ColorSpan, 2> spans{
        core::ColorSpan{core::Column{1}, core::Column{3}, core::SyntaxRole::keyword},
        core::ColorSpan{core::Column{5}, core::Column{9}, core::SyntaxRole::comment}};
    expect(!core::quick_suggest_quiet(spans, core::Column{2}) &&
               !core::quick_suggest_quiet(spans, core::Column{4}) &&
               core::quick_suggest_quiet(spans, core::Column{5}) &&
               core::quick_suggest_quiet(spans, core::Column{8}) &&
               !core::quick_suggest_quiet(spans, core::Column{9}),
           "only a comment or string span covers the typed character");
    const std::array<core::ColorSpan, 1> quoted{
        core::ColorSpan{core::Column{1}, core::Column{4}, core::SyntaxRole::string}};
    expect(core::quick_suggest_quiet(quoted, core::Column{3}), "a string span is quiet too");
    const std::array<core::ColorSpan, 1> unclosed{
        core::ColorSpan{core::Column{2}, core::Column{6}, core::SyntaxRole::error}};
    expect(core::quick_suggest_quiet(unclosed, core::Column{3}) &&
               !core::quick_suggest_quiet(unclosed, core::Column{1}),
           "an unclosed quote (the error role to the line end) is quiet too");
}

// 受け入れの 1・2: 語の頭で 1 通（Invoked）・同じ語の続きで 0 通。届く前に打った字は届いた答えを
// 今の語で絞り、確定の鍵は trigger の自動の面と同じ（Tab は先頭）。既定（通常モードはオン）。
void verify_word_start_request()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    const auto first = typed(editing, "s");
    expect(requests(editing) == 1 && contains(last_sent(editing), invoked) &&
               !contains(last_sent(editing), "triggerCharacter"),
           "the first character of a word asks once with triggerKind Invoked");
    expect(!first.completion.has_value() && editing.controller().completion_open(),
           "the face waits for the answer before it is shown");
    static_cast<void>(typed(editing, "w"));
    expect(requests(editing) == 1, "the next character of the same word asks nothing");
    const auto shown = answered(editing, R"([{"label":"size"},{"label":"swap"}])");
    const bool unchosen = shown.completion.has_value() &&
                          shown.completion.value().selected >= shown.completion.value().rows.size();
    expect(rows(shown) == std::vector<std::string>{"swap"} && unchosen,
           "a late answer is narrowed by the word typed so far and nothing is chosen");
    static_cast<void>(typed(editing, "a"));
    expect(requests(editing) == 1, "typing on in the shown face asks nothing");
    expect(!editing.controller().completion_commits(app::CompletionCommitKey::enter) &&
               editing.controller().completion_commits(app::CompletionCommitKey::tab),
           "Enter does not accept an unchosen row and Tab accepts the top one (D110)");
    static_cast<void>(typed(editing, " t"));
    expect(requests(editing) == 2, "a new word asks again");
    Editing defaults(ghost::lsp_settings(true));
    capable(defaults, false);
    static_cast<void>(typed(defaults, "s"));
    expect(requests(defaults) == 1, "the ordinary-mode switch is on by default");
}

// 語が終わった後に届いた答えは捨てる。答えが 0 件・打った語と同じ綴りの 1 件だけなら出さない。
void verify_answers_dropped()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    static_cast<void>(typed(editing, "s "));
    const auto late = answered(editing, R"([{"label":"size"}])");
    expect(!late.completion.has_value() && !editing.controller().completion_open() &&
               editing.language_server().cancelled().size() == 1,
           "an answer after the word ended is dropped and the request is cancelled");
    static_cast<void>(typed(editing, "a"));
    const auto none = answered(editing, "[]");
    expect(!none.completion.has_value() && !editing.controller().completion_open() &&
               message(none).empty(),
           "an empty answer shows no face and no notice");
    static_cast<void>(typed(editing, " b"));
    const auto same = answered(editing, R"([{"label":"b"}])");
    expect(!same.completion.has_value() && !editing.controller().completion_open(),
           "a single item spelled as the typed word shows no face");
    static_cast<void>(typed(editing, " c"));
    const auto both = answered(editing, R"([{"label":"c"},{"label":"cat"}])");
    expect(rows(both) == std::vector<std::string>{"c", "cat"},
           "the same spelling is shown with other items");
    static_cast<void>(typed(editing, "at"));
    expect(!editing.controller().completion_open(),
           "the face closes once only the typed spelling is left");
    expect(requests(editing) == 4, "every word asked once");
}

// 受け入れの 3: コメントと文字列の中では 0 通（字句器の役割）。行をまたぐ状態は構文の覚えから
// 続ける。字句器の無い言語（`:syntax off`）は中でも開く。数字で始まる語は開かない。
void verify_comments_and_strings()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    static_cast<void>(typed(editing, "// a"));
    expect(requests(editing) == 0, "a word in a line comment asks nothing");
    Editing quoted(quick_settings(true, false));
    capable(quoted, false);
    static_cast<void>(typed(quoted, "\"b"));
    expect(requests(quoted) == 0, "a word in a string asks nothing");
    static_cast<void>(typed(quoted, "\" 1"));
    expect(requests(quoted) == 0, "a word starting with a digit asks nothing");
    static_cast<void>(typed(quoted, " c"));
    expect(requests(quoted) == 1, "a word after the closing quote asks");

    Editing block(quick_settings(true, false));
    capable(block, false, "int main() {}\n/* open\n");
    static_cast<void>(typed(block, "x"));
    expect(requests(block) == 0, "a word inside a block comment opened on an earlier line asks "
                                 "nothing");
    static_cast<void>(typed(block, " */ y"));
    expect(requests(block) == 1, "a word after the comment closes asks");

    Editing plain(quick_settings(true, false));
    capable(plain, false);
    static_cast<void>(run_ex(plain.controller(), "syntax off"));
    static_cast<void>(typed(plain, "// a"));
    expect(requests(plain) == 1, "without the lexer's colors the comment is not told apart");
}

// 受け入れの 4・5・6: IME の確定・スイッチがオフで 0 通、言語サーバーがオフで port に触れない。
// 面が出ている間（手で開いた面・trigger の面）は出さず、trigger と重なれば trigger が勝つ。
void verify_quiet_paths()
{
    Editing ime(quick_settings(true, false));
    capable(ime, false);
    static_cast<void>(ime.controller().apply_frame(app::CommitText{"a"}));
    expect(requests(ime) == 0 && text_of(ime) == "int main() {}|a",
           "a character committed by the IME asks nothing");

    Editing off(quick_settings(false, false));
    capable(off, false);
    static_cast<void>(typed(off, "a"));
    expect(requests(off) == 0, "the switch off asks nothing");

    Editing lsp_off(ghost::plain_settings(true));
    lsp_off.files().hold_at(std::string(ghost::source_path), Bytes{std::string("int x;\n")});
    applied(lsp_off.controller(),
            app::OpenDocument{core::FilePath::parse(ghost::source_path).value()});
    const std::size_t untouched = lsp_off.language_server().touches();
    static_cast<void>(typed(lsp_off, "a b"));
    expect(lsp_off.language_server().touches() == untouched &&
               !lsp_off.controller().completion_open(),
           "without a language server typing touches no port");

    Editing shown(quick_settings(true, false));
    capable(shown, false);
    static_cast<void>(typed(shown, "ab "));
    static_cast<void>(ghost::opened(shown));
    const std::size_t by_hand = requests(shown);
    static_cast<void>(typed(shown, "c"));
    expect(requests(shown) == by_hand, "a word started in a face opened by hand asks nothing");

    Editing dotted(quick_settings(true, false));
    capable(dotted, false);
    static_cast<void>(typed(dotted, "x."));
    expect(requests(dotted) == 2 && contains(last_sent(dotted), R"("triggerCharacter":".")"),
           "a trigger after a word asks with its own kind");
    static_cast<void>(typed(dotted, "s"));
    expect(requests(dotted) == 2, "a word typed in the waiting trigger face asks nothing");

    // trigger が語の字のサーバー（#1844 の M1）: 語の頭の字が trigger なら trigger の 1 通だけ。
    Editing word(quick_settings(true, false));
    word.files().hold_at(std::string(ghost::source_path), Bytes{std::string("int x;\n")});
    applied(word.controller(),
            app::OpenDocument{core::FilePath::parse(ghost::source_path).value()});
    word.language_server().serve(app::ServerStarted{});
    static_cast<void>(word.controller().apply_frame(app::WorkCompleted{}));
    word.language_server().serve(app::ServerMessage{std::string{word_trigger_answer}});
    static_cast<void>(word.controller().apply_frame(app::WorkCompleted{}));
    applied(word.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    static_cast<void>(typed(word, "b"));
    expect(requests(word) == 1 && contains(last_sent(word), R"("triggerCharacter":"b")"),
           "a word character trigger wins over the word start");
}

// 受け入れの 4（Vim）: Vim の INSERT は別のスイッチ（既定オフ）で、使う人が打った鍵だけ。`.`・
// `@a`・`:normal!`・IME の確定では 0 通。確定した語は打った本文として `.` と録画に残る（D110 の
// 自動の面の形）。
void verify_vim_insert()
{
    Editing defaults(ghost::lsp_settings(true));
    capable(defaults, true);
    static_cast<void>(pressed(defaults, "oa"));
    expect(requests(defaults) == 0, "Vim INSERT does not open on a word start by default");

    Editing editing(quick_settings(false, true));
    capable(editing, true);
    static_cast<void>(pressed(editing, "qaoa"));
    expect(requests(editing) == 1 && contains(last_sent(editing), invoked),
           "with quicksuggestvim the first typed character asks once");
    static_cast<void>(pressed(editing, "l"));
    expect(requests(editing) == 1, "the next character of the same word asks nothing");
    static_cast<void>(answered(editing, R"([{"label":"alpha"},{"label":"also"}])"));
    static_cast<void>(pressed(editing, "<Tab><Esc>q"));
    expect(vim_body(editing.controller().frame()) == "int main() {}\nalpha\n",
           "Tab accepts the top row of the word-start face");
    expect(vim_register(editing, U'a') == "oalpha\x1b",
           "the macro holds the accepted word as text");
    static_cast<void>(pressed(editing, "."));
    expect(requests(editing) == 1 && !editing.controller().completion_open() &&
               vim_body(editing.controller().frame()) == "int main() {}\nalpha\nalpha\n",
           "the dot command repeats the word without asking");
    static_cast<void>(pressed(editing, "@a"));
    expect(requests(editing) == 1 && !editing.controller().completion_open(),
           "replaying the macro asks nothing");
    static_cast<void>(editing.controller().press_vim_keys(vim_keys_of("ob")));
    expect(requests(editing) == 1, "keys fed as :normal! ask nothing");
    static_cast<void>(pressed(editing, "<Esc>o"));
    static_cast<void>(editing.controller().apply_frame(app::CommitText{"c"}));
    expect(requests(editing) == 1, "a character committed by the IME asks nothing");
    static_cast<void>(pressed(editing, "<Esc>o// d"));
    expect(requests(editing) == 1, "a word in a comment asks nothing in Vim too");
}
} // namespace

void verify_quick_suggest()
{
    verify_reached_rules();
    verify_word_start_request();
    verify_answers_dropped();
    verify_comments_and_strings();
    verify_quiet_paths();
    verify_vim_insert();
}
} // namespace nenenib::tests
