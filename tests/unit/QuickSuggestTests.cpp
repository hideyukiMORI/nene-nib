// 契約 --completion-face の名前の打ち始めで開く面（Issue #2257・ADR 0200 の決定 7・8・段 2
// の受け入れ の筋）。要求は語の頭で 1 通（`triggerKind=Invoked`）・同じ語の続きで 0
// 通・コメントと文字列の中で 0 通・再生と `:normal!` と IME の確定で 0 通・スイッチがオフで 0
// 通・言語サーバーがオフで port に 触れない。面は trigger の自動の面と同じ形（選ばずに出す・Tab
// は先頭）で、答えが 0 件か打った語と 同じ綴りの 1 件だけなら出さない。替え玉
// ScriptedLanguageServer だけを使い、窓も使わない。
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "ColorSpan.hpp"
#include "Column.hpp"
#include "CommitText.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "DeleteDirection.hpp"
#include "DeleteText.hpp"
#include "DeleteUnit.hpp"
#include "DisplayForm.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "GhostTextSupport.hpp"
#include "GiantLine.hpp"
#include "InsertDateTime.hpp"
#include "InsertText.hpp"
#include "MoveCaret.hpp"
#include "NewTab.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "PasteCommand.hpp"
#include "QuickSuggest.hpp"
#include "Scopes.hpp"
#include "SelectDisplay.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "StepCompletion.hpp"
#include "SwitchPane.hpp"
#include "SyntaxRole.hpp"
#include "TestSupport.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"
#include "VimMode.hpp"
#include "VimNamedRegisters.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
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
// 補完と引数の情報の両方を名乗る答え（引数の情報は `(` と `,` で頼む）。
constexpr std::string_view signature_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."]},"signatureHelpProvider":{"triggerCharacters":["(",","]}}}})";
constexpr std::string_view signature_method = "textDocument/signatureHelp";
constexpr std::string_view add_signature =
    R"({"activeParameter":0,"activeSignature":0,"signatures":[{"label":"add(int a, int b) -> int","parameters":[{"label":[4,9]},{"label":[11,16]}]}]})";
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

// 打ち始めの面の要求を消す後退（1 字・語）。
[[nodiscard]] app::EditorFrame erased(Editing &editing, core::DeleteUnit unit)
{
    return editing.controller().apply_frame(app::DeleteText{core::DeleteDirection::backward, unit});
}

// 補完の n 番目（0 から）の要求に答える（古い要求への遅れた答え）。
[[nodiscard]] app::EditorFrame answered_at(Editing &editing, std::size_t nth,
                                           std::string_view result)
{
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).at(nth), result);
    return editing.controller().apply_frame(app::WorkCompleted{});
}

// main.cpp を content で開き、initialize に answer で答えて、キャレットを本文の終わりへ置く。
void started(Editing &editing, std::string_view answer, std::string_view content)
{
    editing.files().hold_at(std::string(ghost::source_path), Bytes{std::string(content)});
    applied(editing.controller(),
            app::OpenDocument{core::FilePath::parse(ghost::source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
}

void moved(Editing &editing, core::CaretMotion motion)
{
    applied(editing.controller(), app::MoveCaret{motion, core::SelectionAnchoring::collapse});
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
    expect(shown.completion.has_value() &&
               shown.completion.value().origin_column == core::Column{1},
           "the word-start face starts at the head of the word, not at the caret of the answer "
           "(#2268)");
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

// あいまいな候補（#2328）は同じ綴りの判定に数えない。前方一致の行が打った名前と同じ綴りの 1 つ
// だけになったら、あいまいな行が残っていても閉じる。
void verify_spelled_with_fuzzy()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    static_cast<void>(typed(editing, "s"));
    static_cast<void>(answered(editing, R"([{"label":"size"},{"label":"setIndexSize"}])"));
    const auto narrowed = typed(editing, "iz");
    expect(rows(narrowed) == std::vector<std::string>{"size", "setIndexSize"},
           "a fuzzy row follows the prefix row while the name is still being typed");
    static_cast<void>(typed(editing, "e"));
    expect(!editing.controller().completion_open(),
           "the face closes once the only prefix row is the typed spelling, fuzzy rows aside");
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
    started(word, word_trigger_answer, "int x;\n");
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
// 語を頭まで消して打ち直すと、新しい語の頭で頼み直す（打ち始めの面は空の接頭辞で閉じる）。
// Backspace（答えの後・待つ間）・Ctrl+Backspace・Vim の `<C-w>`。trigger の面と手で開いた面は
// 空の接頭辞のまま保つ（今の形）。
void verify_retyped_word()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    static_cast<void>(typed(editing, "s"));
    static_cast<void>(answered(editing, R"([{"label":"size"},{"label":"swap"}])"));
    static_cast<void>(erased(editing, core::DeleteUnit::character));
    expect(!editing.controller().completion_open(),
           "erasing the word to its head closes the word-start face");
    static_cast<void>(typed(editing, "v"));
    const auto fresh = answered(editing, R"([{"label":"value"},{"label":"size"}])");
    expect(requests(editing) == 2 && rows(fresh) == std::vector<std::string>{"value"},
           "the retyped first character asks again and shows its own answer");

    Editing waiting(quick_settings(true, false));
    capable(waiting, false);
    static_cast<void>(typed(waiting, "s"));
    static_cast<void>(erased(waiting, core::DeleteUnit::character));
    expect(!waiting.controller().completion_open() &&
               waiting.language_server().cancelled().size() == 1,
           "erasing the word while waiting closes the face and cancels the request");
    static_cast<void>(typed(waiting, "v"));
    expect(requests(waiting) == 2, "the retyped word asks again after a cancelled request");

    Editing word(quick_settings(true, false));
    capable(word, false);
    static_cast<void>(typed(word, "sw"));
    static_cast<void>(erased(word, core::DeleteUnit::word));
    static_cast<void>(typed(word, "v"));
    expect(requests(word) == 2 && word.controller().completion_open(),
           "Ctrl+Backspace erasing the word lets the next word start ask again");

    Editing vim(quick_settings(false, true));
    capable(vim, true);
    static_cast<void>(pressed(vim, "osw"));
    static_cast<void>(pressed(vim, "<C-w>"));
    expect(!vim.controller().completion_open(), "Vim's <C-w> to the word head closes the face");
    static_cast<void>(pressed(vim, "v"));
    expect(requests(vim) == 2, "the retyped word in Vim INSERT asks again");

    Editing dotted(quick_settings(true, false));
    capable(dotted, false);
    static_cast<void>(typed(dotted, "x.s"));
    static_cast<void>(erased(dotted, core::DeleteUnit::character));
    expect(dotted.controller().completion_open() && requests(dotted) == 2,
           "a trigger face keeps its empty prefix");

    Editing by_hand(quick_settings(true, false));
    capable(by_hand, false);
    static_cast<void>(typed(by_hand, "ab "));
    static_cast<void>(ghost::opened(by_hand));
    static_cast<void>(typed(by_hand, "m"));
    static_cast<void>(erased(by_hand, core::DeleteUnit::character));
    expect(by_hand.controller().completion_open(), "a face opened by hand keeps its empty prefix");
}

// 既定オンの下で別の開き方と重なる筋: 1 字目の直後の Ctrl+Space・isIncomplete の出し直し・答えの
// 前のタブの切り替えとキャレットの移動・貼り付けと日時の差し込み・語の頭と語の途中・引数の情報の札。
void verify_overlap_requests()
{
    Editing by_hand(ghost::lsp_settings(true));
    capable(by_hand, false);
    static_cast<void>(typed(by_hand, "s"));
    static_cast<void>(ghost::opened(by_hand));
    expect(requests(by_hand) == 2 && by_hand.language_server().cancelled().size() == 1,
           "Ctrl+Space right after the first character cancels the word-start request and asks "
           "again by hand");
    static_cast<void>(answered_at(by_hand, 0, R"([{"label":"stale"}])"));
    const auto hand = answered(by_hand, R"([{"label":"size"}])");
    const std::vector<std::string> hand_rows = rows(hand);
    expect(std::ranges::find(hand_rows, "size") != hand_rows.end() &&
               std::ranges::find(hand_rows, "stale") == hand_rows.end(),
           "the late word-start answer is dropped and the face shows the answer by hand");

    Editing incomplete(ghost::lsp_settings(true));
    capable(incomplete, false);
    static_cast<void>(typed(incomplete, "s"));
    const auto first = answered(
        incomplete, R"({"isIncomplete":true,"items":[{"label":"size"},{"label":"swap"}]})");
    static_cast<void>(typed(incomplete, "w"));
    const auto narrowed = incomplete.controller().frame();
    expect(rows(first) == std::vector<std::string>{"size", "swap"} && requests(incomplete) == 2 &&
               rows(narrowed) == std::vector<std::string>{"swap"},
           "an incomplete word-start answer asks again on the next key and narrows meanwhile");
}

// 答えの前のタブの切り替えとキャレットの移動は面を閉じ、遅れた答えを捨てる。貼り付けと日時の差し込み
// は頼まない。
void verify_overlap_closing()
{
    Editing switched(ghost::lsp_settings(true));
    capable(switched, false);
    static_cast<void>(typed(switched, "s"));
    static_cast<void>(switched.controller().apply_frame(app::NewTab{}));
    expect(!switched.controller().completion_open(), "switching tabs closes the waiting face");
    const auto late = answered(switched, R"([{"label":"size"}])");
    expect(!late.completion.has_value(), "the answer after the tab switch shows nothing");

    Editing moved_away(ghost::lsp_settings(true));
    capable(moved_away, false);
    static_cast<void>(typed(moved_away, "s"));
    moved(moved_away, core::CaretMotion::document_start);
    const auto away = answered(moved_away, R"([{"label":"size"}])");
    expect(!moved_away.controller().completion_open() && !away.completion.has_value(),
           "moving the caret away closes the waiting face and drops the answer");

    Editing pasted(ghost::lsp_settings(true));
    capable(pasted, false);
    pasted.clipboard().hold(std::string{"alpha"});
    static_cast<void>(pasted.controller().apply_frame(app::PasteCommand{}));
    static_cast<void>(pasted.controller().apply_frame(app::InsertDateTime{}));
    expect(requests(pasted) == 0 && text_of(pasted) != "int main() {}|",
           "a paste and an inserted date ask nothing");
}

// 語の頭に置いたキャレットで打てば 1 通・語の途中は 0 通。引数の情報の札が出ている間も開く。
void verify_overlap_places()
{
    Editing head(ghost::lsp_settings(true));
    capable(head, false, "int main() {}\nfoo");
    moved(head, core::CaretMotion::line_start);
    static_cast<void>(typed(head, "x"));
    expect(requests(head) == 1, "a character typed at the head of a word asks once");
    Editing middle(ghost::lsp_settings(true));
    capable(middle, false, "int main() {}\nfoo");
    moved(middle, core::CaretMotion::previous_character);
    static_cast<void>(typed(middle, "x"));
    expect(requests(middle) == 0, "a character typed inside a word asks nothing");

    Editing tip(ghost::lsp_settings(true));
    started(tip, signature_answer, "int add(int a, int b);\nint main() {}\n");
    static_cast<void>(tip.controller().apply_frame(app::InsertText{"add"}));
    static_cast<void>(tip.controller().apply_frame(app::InsertText{"("}));
    auto &server = tip.language_server();
    const auto asked = server.requests(signature_method);
    expect(asked.size() == 1, "typing ( asks for the signature");
    if (!asked.empty())
    {
        server.answer(asked.back(), add_signature);
    }
    static_cast<void>(tip.controller().apply_frame(app::WorkCompleted{}));
    const auto both = typed(tip, "b");
    expect(both.signature.has_value() && tip.controller().completion_open() && requests(tip) == 1,
           "the first character of an argument opens the face while the signature tip stays");
}
// isIncomplete の出し直しを待つ間に、手元の絞りが打った語と同じ綴りの 1 行だけになったら、面は
// 隠して出し直しは生かす（独立レビューの m3 の裁定）。隠している間の鍵は面が無いときと同じ。答えに
// ほかの候補があれば出し、同じ綴りの 1 行だけなら閉じる。
void verify_hidden_spelling()
{
    Editing longer(ghost::lsp_settings(true));
    capable(longer, false);
    static_cast<void>(typed(longer, "s"));
    static_cast<void>(
        answered(longer, R"({"isIncomplete":true,"items":[{"label":"size"},{"label":"swap"}]})"));
    const auto hidden = typed(longer, "ize");
    const bool keys_pass = !longer.controller().completion_active() &&
                           !longer.controller().completion_commits(app::CompletionCommitKey::tab) &&
                           !longer.controller().completion_commits(app::CompletionCommitKey::enter);
    expect(!hidden.completion.has_value() && longer.controller().completion_open() && keys_pass &&
               requests(longer) == 4,
           "a single row spelled as the typed word is hidden while the refresh is awaited and "
           "Tab and Enter pass to the text");
    const std::string before = text_of(longer);
    static_cast<void>(
        longer.controller().apply_frame(app::StepCompletion{app::CompletionStep::next}));
    static_cast<void>(longer.controller().apply_frame(app::ChooseCompletion{}));
    expect(!longer.controller().frame().completion.has_value() && text_of(longer) == before,
           "the arrow keys and a choice do nothing to the hidden face");
    const auto more = answered(
        longer,
        R"({"isIncomplete":false,"items":[{"label":"size"},{"label":"size_t"},{"label":"size_type"}]})");
    expect(rows(more) == std::vector<std::string>{"size", "size_t", "size_type"} &&
               requests(longer) == 4,
           "the refreshed answer with longer names shows the face");

    Editing same(ghost::lsp_settings(true));
    capable(same, false);
    static_cast<void>(typed(same, "s"));
    static_cast<void>(
        answered(same, R"({"isIncomplete":true,"items":[{"label":"si"},{"label":"swap"}]})"));
    static_cast<void>(typed(same, "i"));
    expect(same.controller().completion_open() && requests(same) == 2,
           "the refresh is kept alive while the same spelling is hidden");
    const auto closed = answered(same, R"({"isIncomplete":true,"items":[{"label":"si"}]})");
    expect(!closed.completion.has_value() && !same.controller().completion_open(),
           "the refreshed answer with only the same spelling closes the face");
}
// Vim の打ち始めの面を Ctrl-n で engine の補完へ移した後は、候補が打った語と同じ綴りの 1 つでも
// 面を出し、Ctrl-p と ↑↓ は面の鍵のまま（隠すのは engine の外の打ち始めの面だけ・2 回目のレビューの
// m1）。
void verify_vim_engine_single()
{
    Editing editing(quick_settings(false, true));
    capable(editing, true);
    static_cast<void>(pressed(editing, "os"));
    static_cast<void>(answered(editing, R"([{"label":"size"}])"));
    expect(editing.controller().completion_active(), "the single row is shown before Ctrl-n");
    const auto moved_in = pressed(editing, "<C-n>");
    expect(vim_body(moved_in) == "int main() {}\nsize\n" &&
               editing.controller().completion_active() &&
               editing.controller().completion_takes_arrows() &&
               rows(moved_in) == std::vector<std::string>{"size"},
           "after Ctrl-n the engine's face keeps its single row shown and takes the arrows");
}
// 打ち始めの面も自分で登録するスニペットの読みを 1 回だけ頼む（ADR 0205 の決定 5・#2264 の
// レビュー m1 / m5）。読むのは最初の面の 1 回で、続く字と次の語の面は頼まない。自動の面には
// スニペットの行を出さない（決定 7）。
void verify_user_snippet_read()
{
    Editing editing(quick_settings(true, false));
    capable(editing, false);
    expect(editing.snippets().requests() == 0, "starting the server reads no snippets");
    static_cast<void>(typed(editing, "s"));
    expect(editing.snippets().requests() == 1, "the first word-start face asks for one read");
    static_cast<void>(typed(editing, "w t"));
    expect(requests(editing) == 2 && editing.snippets().requests() == 1,
           "later faces do not ask again");
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{
        "all.code-snippets", std::string(R"j({"Sz": {"prefix": "sz", "body": "SZ"}})j")});
    editing.snippets().serve(core::user_snippet_book(sources));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(typed(editing, " s"));
    const auto shown = answered(editing, R"([{"label":"size"},{"label":"swap"}])");
    expect(rows(shown) == std::vector<std::string>{"size", "swap"},
           "after the read the word-start face still shows no snippet of one's own");
}

// 語の頭の窓は文書の頭から遠くても同じ（窓の頭で割れた字は飛ばす）・巨大な行は字句器を通さず
// 頼む・2 枠の後ろの枠で打っても頼む。
void verify_word_start_places()
{
    Editing far(quick_settings(true, false));
    std::string wide = "int main() {}\n";
    for (std::size_t index = 0; index < 30; ++index)
    {
        wide += "\xE3\x81\x82";
    }
    // 窓（64 バイト）の頭は 3 バイトの字の途中に掛かる。
    capable(far, false, wide + "  ");
    static_cast<void>(typed(far, "s"));
    expect(requests(far) == 1U,
           "a word start far from the head of the document asks once past a split character");
    Editing giant(quick_settings(true, false));
    capable(giant, false,
            "int main() {}\n" + std::string(core::giant_line_threshold + 10, 'q') + " /* ");
    static_cast<void>(giant.controller().apply(app::SelectDisplay{core::DisplayForm::text}));
    moved(giant, core::CaretMotion::document_end);
    static_cast<void>(typed(giant, "s"));
    expect(requests(giant) == 1U,
           "on a giant line the lexer is not run, so a word after /* still asks");
    Editing split(quick_settings(true, false));
    capable(split, false);
    static_cast<void>(split.controller().apply_frame(app::SplitPane{core::SplitLayout::vertical}));
    static_cast<void>(split.controller().apply_frame(app::SwitchPane{}));
    static_cast<void>(typed(split, "s"));
    expect(requests(split) == 1, "a word start in the second pane asks once");
}
} // namespace

void verify_quick_suggest()
{
    verify_reached_rules();
    verify_word_start_request();
    verify_answers_dropped();
    verify_spelled_with_fuzzy();
    verify_comments_and_strings();
    verify_quiet_paths();
    verify_vim_insert();
    verify_retyped_word();
    verify_overlap_requests();
    verify_overlap_closing();
    verify_overlap_places();
    verify_hidden_spelling();
    verify_vim_engine_single();
    verify_user_snippet_read();
    verify_word_start_places();
}
} // namespace nenenib::tests
