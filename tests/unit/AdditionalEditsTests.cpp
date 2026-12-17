// 補完の確定の `additionalTextEdits`（#2266・ADR 0200 の 2026-12-11 の追補・段 3 の自動の
// import）。core の組み方（completion_edit_plan・--lsp-answers の中）と、application の確定の道
// （--completion-face の中: 通常モード・Vim の INSERT・録画・undo 1 回・穴埋めとの組・CRLF・全角・
// 重なる・範囲の外・スイッチのオフ・2 枠）。替え玉 ScriptedLanguageServer だけを使う。
#include "CaretMotion.hpp"
#include "ChooseCompletion.hpp"
#include "Column.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionEditPlan.hpp"
#include "CompletionEditRequest.hpp"
#include "CompletionEdits.hpp"
#include "CompletionStep.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "JsonNull.hpp"
#include "JsonParse.hpp"
#include "JsonValue.hpp"
#include "LineNumber.hpp"
#include "LspAnswers.hpp"
#include "LspPosition.hpp"
#include "LspPositionEncoding.hpp"
#include "LspRange.hpp"
#include "LspTextEdit.hpp"
#include "MoveCaret.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "PlaceCaret.hpp"
#include "Scopes.hpp"
#include "ScrollLines.hpp"
#include "SelectEditMode.hpp"
#include "SelectionAnchoring.hpp"
#include "SelectionPresence.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "ShiftIndent.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "StepCompletion.hpp"
#include "SwitchPane.hpp"
#include "TestSupport.hpp"
#include "TextBuffer.hpp"
#include "TextPosition.hpp"
#include "TextViewGeometry.hpp"
#include "ToggleComment.hpp"
#include "VimBlockEdit.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimMode.hpp"
#include "VimRegister.hpp"
#include "VimState.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <cstddef>
#include <cstdint>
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

// ------------------------------------------------------------------ core の組み方

[[nodiscard]] core::LspTextEdit edit_of(std::size_t line, std::size_t start, std::size_t end,
                                        std::string text)
{
    return core::LspTextEdit{
        .range = core::LspRange{.start = core::LspPosition{.line = line, .character = start},
                                .end = core::LspPosition{.line = line, .character = end}},
        .new_text = std::move(text)};
}

[[nodiscard]] core::VimBlockEdit main_of(std::size_t begin, std::size_t end, std::string text)
{
    return core::VimBlockEdit{.range = core::OffsetRange{core::Offset{begin}, core::Offset{end}},
                              .utf8 = std::move(text)};
}

// 組んだ列を本文に当てた結果（重ならない・順の列を後ろから当てる）。
[[nodiscard]] std::string applied_plan(std::string text, const core::CompletionEditPlan &plan)
{
    for (auto piece = plan.pieces.rbegin(); piece != plan.pieces.rend(); ++piece)
    {
        text.replace(piece->range.begin.value, piece->range.end.value - piece->range.begin.value,
                     piece->utf8);
    }
    return text;
}

// 本体と追加の編集の外の条件（既定は UTF-8・fresh_from なし・上限なし）。本体と追加の編集は
// plan_for が置く。
[[nodiscard]] core::CompletionEditRequest
conditions(std::optional<core::Offset> fresh_from = std::nullopt,
           core::LspPositionEncoding encoding = core::LspPositionEncoding::utf8,
           std::size_t limit = SIZE_MAX)
{
    return core::CompletionEditRequest{.main = {},
                                       .additional = {},
                                       .encoding = encoding,
                                       .fresh_from = fresh_from,
                                       .limit = limit};
}

[[nodiscard]] std::optional<core::CompletionEditPlan>
plan_for(const core::TextBuffer &text, const core::VimBlockEdit &main,
         const std::vector<core::LspTextEdit> &additional,
         core::CompletionEditRequest request = conditions())
{
    request.main = main;
    request.additional = additional;
    return core::completion_edit_plan(text, request);
}

void verify_plan_shapes()
{
    // 0: "import a\n" (0..9)、1: "x.if" (9..13)。本体は `if`（11..13）を置き換える。
    const std::string source = "import a\nx.if";
    const auto text = core::TextBuffer::from_utf8(source).value();
    const auto main = main_of(11, 13, "if x {}");
    const auto postfix = plan_for(text, main, {edit_of(1, 0, 2, "")});
    expect(postfix.has_value() && applied_plan(source, postfix.value()) == "import a\nif x {}" &&
               postfix.value().main_at == core::Offset{9},
           "an edit that ends where the main edit begins (the postfix receiver) goes before it and "
           "moves the main edit back");
    const auto both =
        plan_for(text, main, {edit_of(0, 8, 8, "\nimport b"), edit_of(0, 0, 0, "// h\n")});
    expect(both.has_value() &&
               applied_plan(source, both.value()) == "// h\nimport a\nimport b\nx.if x {}" &&
               both.value().main_at == core::Offset{25} && both.value().pieces.size() == 3U,
           "several edits before the main edit are sorted by their place and shift it");
    expect(!plan_for(text, main, {edit_of(0, 0, 0, "a"), edit_of(0, 0, 0, "b")}).has_value(),
           "two inserts at the same place overlap (LSP: including the same insert position)");
    expect(!plan_for(text, main, {edit_of(0, 0, 3, "a"), edit_of(0, 2, 5, "b")}).has_value(),
           "additional edits that overlap each other are refused");
    expect(!plan_for(text, main, {edit_of(1, 2, 2, "y")}).has_value() &&
               !plan_for(text, main, {edit_of(1, 1, 3, "")}).has_value(),
           "an edit at the start of the main edit or across it is refused");
    expect(!plan_for(text, main, {edit_of(1, 4, 4, "!")}).has_value(),
           "an edit after the main edit is refused without a fresh_from");
    expect(plan_for(text, main_of(0, 0, "z"), {edit_of(1, 4, 4, "!")}, conditions(core::Offset{9}))
               .has_value(),
           "an edit after fresh_from is kept");
    expect(!plan_for(text, main, {edit_of(7, 0, 0, "far")}).has_value() &&
               !plan_for(text, main, {edit_of(0, 3, 40, "")}).has_value(),
           "a range outside the document (a line past the end or a column past the line) is "
           "refused instead of being clamped");
    expect(
        !plan_for(text, main, {edit_of(0, 0, 0, "1234")},
                  conditions(std::nullopt, core::LspPositionEncoding::utf8, source.size() + 8U))
                .has_value() &&
            plan_for(text, main, {edit_of(0, 0, 0, "1")},
                     conditions(std::nullopt, core::LspPositionEncoding::utf8, source.size() + 6U))
                .has_value(),
        "the result must fit the document limit with the main edit counted");
    const auto empty_main = plan_for(text, main_of(13, 13, "x"), {edit_of(0, 0, 0, "ab")});
    expect(empty_main.has_value() && empty_main.value().main_at == core::Offset{15},
           "an empty main edit is not moved by its own length");
}

// 本体より後ろの編集の残り: 本体の行で fresh_from より前は断る・fresh_from より後ろの 2 つは本体の
// 後ろに順に並ぶ・始まりが終わりより後ろの範囲は断る。
void verify_plan_after_main()
{
    // 0: "import a\n" (0..9)、1: "x.if;\n" (9..15)、2: "z" (15..16)。
    const std::string source = "import a\nx.if;\nz";
    const auto text = core::TextBuffer::from_utf8(source).value();
    const auto main = main_of(11, 13, "if x {}");
    expect(!plan_for(text, main, {edit_of(1, 5, 5, "!")}, conditions(core::Offset{15})).has_value(),
           "an edit after the main edit on its own line is refused even with a fresh_from");
    const auto later = plan_for(text, main, {edit_of(2, 1, 1, "b"), edit_of(2, 0, 0, "a")},
                                conditions(core::Offset{15}));
    expect(later.has_value() && later.value().pieces.size() == 3U &&
               later.value().pieces.front().utf8 == "if x {}" &&
               applied_plan(source, later.value()) == "import a\nx.if x {};\nazb" &&
               later.value().main_at == core::Offset{11},
           "two edits after fresh_from follow the main edit in their order and do not move it");
    core::LspTextEdit backwards = edit_of(0, 5, 5, "");
    backwards.range.end.character = 2;
    expect(!plan_for(text, main, {backwards}).has_value(),
           "a range whose start is after its end is refused");
}

void verify_plan_units()
{
    // UTF-16 の位置: 全角 2 字（各 3 バイト・1 単位）の行。
    const std::string source = "// あい\nx";
    const auto text = core::TextBuffer::from_utf8(source).value();
    const auto wide = plan_for(text, main_of(10, 11, "xy"), {edit_of(0, 3, 5, "かき")},
                               conditions(std::nullopt, core::LspPositionEncoding::utf16));
    expect(wide.has_value() && applied_plan(source, wide.value()) == "// かき\nxy",
           "UTF-16 positions of wide characters are turned into bytes by the one conversion");
    expect(!plan_for(text, main_of(10, 11, "xy"), {edit_of(0, 3, 4, "")}).has_value(),
           "a UTF-8 position inside a character is refused");
    const std::vector<core::VimBlockEdit> pieces{main_of(0, 2, "abcd"), main_of(5, 5, "z"),
                                                 main_of(8, 9, "")};
    expect(core::offset_after_edits(pieces, core::Offset{5}) == core::Offset{8} &&
               core::offset_after_edits(pieces, core::Offset{1}) == core::Offset{0} &&
               core::offset_after_edits(pieces, core::Offset{10}) == core::Offset{12},
           "offset_after_edits moves a place by the edits that end at or before it and a place "
           "inside a replaced span to its start");
}

[[nodiscard]] core::JsonValue json(std::string_view text)
{
    auto parsed = core::parse_json(text);
    expect(parsed.has_value(), "the test JSON parses");
    return parsed.has_value() ? std::move(parsed).value() : core::JsonValue{core::JsonNull{}};
}

void verify_plan_reading()
{
    const auto items = core::lsp_completion_items(json(
        R"([{"label":"a","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"#i\n"}]},)"
        R"({"label":"b","additionalTextEdits":[{"newText":"x"}]},{"label":"c"}])"));
    expect(items.has_value() && items.value().items.at(0).additional_edits.size() == 1U &&
               items.value().items.at(0).additional_edits.front().new_text == "#i\n" &&
               items.value().items.at(1).additional_edits.empty() &&
               items.value().items.at(2).additional_edits.empty(),
           "additionalTextEdits are read; a broken list is dropped whole and the item stays");
}

// ------------------------------------------------------------------ application の確定の道

constexpr std::string_view source_path = "C:\\work\\main.cpp";
constexpr std::string_view clangd_command = R"("C:\LLVM\bin\clangd.exe" --log=error)";
constexpr std::string_view utf8_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"positionEncoding":"utf-8","textDocumentSync":2,"completionProvider":{"triggerCharacters":["."]}}}})";
constexpr std::string_view utf16_answer =
    R"({"jsonrpc":"2.0","id":1,"result":{"capabilities":{"textDocumentSync":2,"completionProvider":{"triggerCharacters":["."]}}}})";
constexpr std::string_view completion_method = "textDocument/completion";
constexpr std::size_t shown_lines = 6;

// 0 行目の頭に `#include <fake>` の 1 行を足す候補。
constexpr std::string_view import_item =
    R"([{"label":"fakeimport","insertText":"fakeimport","additionalTextEdits":[{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":0}},"newText":"#include <fake>\n"}]}])";

[[nodiscard]] std::string item_with(std::string_view edits)
{
    return R"([{"label":"fakeimport","insertText":"fakeimport","additionalTextEdits":)" +
           std::string(edits) + "}]";
}

[[nodiscard]] std::string range_json(std::size_t line, std::size_t start, std::size_t end)
{
    return R"({"start":{"line":)" + std::to_string(line) + R"(,"character":)" +
           std::to_string(start) + R"(},"end":{"line":)" + std::to_string(line) +
           R"(,"character":)" + std::to_string(end) + "}}";
}

[[nodiscard]] std::string edit_json(std::size_t line, std::size_t start, std::size_t end,
                                    std::string_view text)
{
    return R"({"range":)" + range_json(line, start, end) + R"(,"newText":")" + std::string(text) +
           R"("})";
}

[[nodiscard]] SettingsReading lsp_settings(bool auto_import, bool snippets = true,
                                           bool quick = false)
{
    auto settings = core::default_editor_settings();
    settings.lsp = true;
    settings.lsp_commands = {{"cpp", std::string{clangd_command}}};
    settings =
        core::feature_set(std::move(settings), core::EditorFeature::auto_import, auto_import);
    settings = core::feature_set(std::move(settings), core::EditorFeature::snippets, snippets);
    // 打ち始めの面の要求を混ぜない（送った要求の最後に答える）。
    settings = core::feature_set(std::move(settings), core::EditorFeature::quick_suggest, quick);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

void capable(Editing &editing, std::string_view text, bool vim,
             std::string_view answer = utf8_answer)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    editing.language_server().serve(app::ServerStarted{});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    editing.language_server().serve(app::ServerMessage{std::string{answer}});
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_end, core::SelectionAnchoring::collapse});
    if (vim)
    {
        applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    }
}

void answer(Editing &editing, std::string_view result)
{
    auto &server = editing.language_server();
    server.answer(server.requests(completion_method).back(), result);
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

void typed(Editing &editing, std::string_view text)
{
    for (const char byte : text)
    {
        static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string(1, byte)}));
    }
}

void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

void chosen(Editing &editing)
{
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
}

void undone(Editing &editing)
{
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
}

// 通常モードの本文（行は | で区切る）。
[[nodiscard]] std::string text_of(Editing &editing)
{
    return applied(editing.controller(), app::WorkCompleted{});
}

[[nodiscard]] std::string body(Editing &editing)
{
    return vim_body(editing.controller().frame());
}

[[nodiscard]] std::size_t caret_line(Editing &editing)
{
    return editing.controller().frame().caret.position.line.value;
}

[[nodiscard]] std::size_t caret_column(Editing &editing)
{
    return editing.controller().frame().caret.position.column.value;
}

[[nodiscard]] std::string drawn(Editing &editing)
{
    std::string text;
    for (const app::LineView &line : editing.controller().frame().lines)
    {
        if (line.selection.presence == core::SelectionPresence::present)
        {
            const std::size_t begin = line.selection.begin.value - 1U;
            text += line.text.substr(begin, line.selection.end.value - 1U - begin);
        }
    }
    return text;
}

// 前に 1 つ（ファイルの頭の import）。確定と一緒に当たり、キャレットは語の終わり、undo 1 回で
// 確定の前に戻る。補完の項目の能力の resolveSupport は `additionalTextEdits`（#2270）と、選んで
// いる行の説明の `documentation` `detail`（#2347）。
void verify_import_before()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    // 補完の項目の能力（codeAction の resolveSupport は別の欄）。
    expect(
        editing.language_server().sent().front().find(
            R"("completionItem":{"snippetSupport":true,"documentationFormat":["plaintext"],"resolveSupport":{"properties":["additionalTextEdits","documentation","detail"]}})") !=
            std::string::npos,
        "initialize offers completionItem/resolve for additionalTextEdits (#2270) and the note "
        "(#2347)");
    typed(editing, "x.");
    answer(editing, import_item);
    chosen(editing);
    expect(text_of(editing) == "#include <fake>|int main() {}|x.fakeimport" &&
               caret_line(editing) == 3U &&
               caret_column(editing) == std::string("x.fakeimport").size() + 1U,
           "the import goes in with the commit and the caret ends after the word");
    undone(editing);
    expect(text_of(editing) == "int main() {}|x." && caret_line(editing) == 2U &&
               caret_column(editing) == 3U,
           "one undo takes back the word and the import together");
}

// rust-analyzer の後置の補完の形: 本体はスニペットで `if` を置き換え、追加の編集が受け手の `x.`
// を消す。穴埋めの場所は消した分だけ前へずれた所に在る。
void verify_postfix_with_snippet()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing,
           R"([{"label":"if","filterText":"if","insertTextFormat":2,"textEdit":{"range":)" +
               range_json(1, 2, 2) + R"(,"newText":"if ${1:x} {$0}"},"additionalTextEdits":[)" +
               edit_json(1, 0, 2, "") + "]}]");
    typed(editing, "if");
    chosen(editing);
    expect(text_of(editing) == "int main() {}|if x {}" && drawn(editing) == "x" &&
               editing.controller().snippet_active(),
           "the receiver is removed and the first field is chosen where it now is");
    typed(editing, "y");
    expect(text_of(editing) == "int main() {}|if y {}",
           "typing replaces the field at its moved place");
    undone(editing);
    undone(editing);
    expect(text_of(editing) == "int main() {}|x.if", "undo takes back the commit as one unit");
}

// 後ろに 1 つ（キャレットの行より後ろ）と、前後の組。キャレットの行の本体より後ろは古い位置かも
// しれないので、在れば全部を捨てて本体だけを当てる。
void verify_after_and_several()
{
    Editing editing(lsp_settings(true));
    capable(editing, "\nint main() {}\n", false);
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    typed(editing, "x.");
    answer(editing, item_with("[" + edit_json(1, 13, 13, " // used") + "," +
                              edit_json(0, 0, 0, "#pragma once\\n") + "]"));
    chosen(editing);
    expect(text_of(editing) == "#pragma once|x.fakeimport|int main() {} // used|" &&
               caret_line(editing) == 2U,
           "edits before and after the word go in together");
    undone(editing);
    expect(text_of(editing) == "x.|int main() {}|", "one undo takes all of them back");

    Editing same_line(lsp_settings(true));
    capable(same_line, "\nint main() {}\n", false);
    applied(same_line.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    typed(same_line, "x.");
    answer(same_line, item_with("[" + edit_json(0, 2, 2, ";") + "]"));
    chosen(same_line);
    expect(text_of(same_line) == "x.fakeimport|int main() {}|",
           "an edit on the caret line after the word is dropped with the rest");
}

// 仕様に反する答え（重なる・範囲の外）は追加の編集を全部捨てて本体だけを当てる（知らせなし）。
void verify_refused_answers()
{
    const std::vector<std::string> broken{
        "[" + edit_json(0, 0, 0, "a") + "," + edit_json(0, 0, 0, "b") + "]",
        "[" + edit_json(0, 0, 3, "a") + "," + edit_json(0, 2, 5, "b") + "]",
        "[" + edit_json(1, 0, 3, "") + "]",
        "[" + edit_json(9, 0, 0, "far") + "]",
        "[" + edit_json(0, 0, 99, "") + "]",
        "[" + edit_json(0, 0, 0, "ok") + "," + edit_json(9, 0, 0, "far") + "]"};
    for (const std::string &edits : broken)
    {
        Editing editing(lsp_settings(true));
        capable(editing, "int main() {}\n", false);
        typed(editing, "x.");
        answer(editing, item_with(edits));
        chosen(editing);
        expect(text_of(editing) == "int main() {}|x.fakeimport" &&
                   !editing.controller().frame().command_message.has_value(),
               "an answer against the rules drops every additional edit and says nothing");
    }
}

// CRLF の文書は newText の改行を文書の形にする。UTF-16 の位置は全角を含む行でも 1 本の変換で写す。
void verify_newlines_and_units()
{
    Editing crlf(lsp_settings(true));
    capable(crlf, "int main() {}\r\n", false);
    typed(crlf, "x.");
    answer(crlf, import_item);
    chosen(crlf);
    expect(crlf.controller().text().text() == "#include <fake>\r\nint main() {}\r\nx.fakeimport",
           "the import takes the newline of the document");

    Editing wide(lsp_settings(true));
    capable(wide, "// あい\n", false, utf16_answer);
    typed(wide, "x.");
    answer(wide, item_with("[" + edit_json(0, 3, 5, "かき") + "]"));
    chosen(wide);
    expect(text_of(wide) == "// かき|x.fakeimport",
           "UTF-16 positions on a line with wide characters land on the right bytes");
}

// スイッチがオフなら追加の編集を持つ候補は面に出ない（後置の補完の壊れた本文を入れない）。
void verify_switch_off()
{
    Editing editing(lsp_settings(false));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, R"([{"label":"fakeimport","additionalTextEdits":[)" + edit_json(0, 0, 0, "#i") +
                        R"(]},{"label":"plain"}])");
    const auto face = editing.controller().frame().completion;
    expect(face.has_value() && face.value().total == 1U,
           "with the switch off an item with additional edits is left out of the list");
    chosen(editing);
    expect(text_of(editing) == "int main() {}|x.plain", "the other item commits as before");
}

// Vim の INSERT: 確定で当て、Esc の後の u 1 回で INSERT の打鍵ごと戻る。録画は打った語だけで、
// 再生は追加の編集を当てない（限界）。
void verify_vim()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\nab", true);
    pressed(editing, "Ax.");
    answer(editing, import_item);
    pressed(editing, "<Tab>");
    expect(body(editing) == "#include <fake>\nint main() {}\nabx.fakeimport" &&
               editing.controller().vim_state().mode == core::VimMode::insert &&
               caret_column(editing) == std::string("abx.fakeimport").size() + 1U,
           "the Vim INSERT commit applies the import and stays in INSERT after the word");
    pressed(editing, "<C-u>");
    expect(body(editing) == "#include <fake>\nint main() {}\nab",
           "the start of the INSERT moved with the import (Ctrl-u stops at it, not at the line "
           "start)");
    pressed(editing, "<Esc>u");
    expect(body(editing) == "int main() {}\nab", "one u takes back the INSERT with the import");

    Editing recording(lsp_settings(true));
    capable(recording, "int main() {}\n", true);
    pressed(recording, "qaox.");
    answer(recording, import_item);
    pressed(recording, "<Tab><Esc>q");
    expect(body(recording) == "#include <fake>\nint main() {}\nx.fakeimport\n",
           "the import goes in while recording");
    const core::VimState &vim = recording.controller().vim_state();
    expect(vim.registers.registers.at(core::vim_register_index(U'a').value_or(0)).value().text ==
               "ox.fakeimport\x1b",
           "the macro holds the typed word only");
    pressed(recording, "@a");
    expect(body(recording) == "#include <fake>\nint main() {}\nx.fakeimport\nx.fakeimport\n",
           "the replay does not apply the import again (limit)");
}

// 矩形の INSERT（`<C-v>` の `c` `C` `I` `A`）の間は追加の編集を当てず本体だけ。Esc が 1 行目に
// 打った本文を残りの行へ写す（engine の覚えの行が追加の編集で古くならない・レビュー M1）。
void verify_vim_block()
{
    const std::vector<std::pair<std::string, std::string>> cases{
        {"c", "int main() {}\nx.fakeimportb\nx.fakeimportd\nx.fakeimportf"},
        {"C", "int main() {}\nx.fakeimport\nx.fakeimport\nx.fakeimport"},
        {"I", "int main() {}\nx.fakeimportab\nx.fakeimportcd\nx.fakeimportef"},
        {"A", "int main() {}\nax.fakeimportb\ncx.fakeimportd\nex.fakeimportf"}};
    for (const auto &[key, expected] : cases)
    {
        Editing editing(lsp_settings(true));
        capable(editing, "int main() {}\nab\ncd\nef", true);
        pressed(editing, "ggj<C-v>jj" + key + "x.");
        answer(editing, import_item);
        pressed(editing, "<Tab><Esc>");
        expect(body(editing) == expected,
               "a block INSERT commits the word only and Esc copies it to every line");
    }
    // スニペットの候補も矩形の INSERT の間は平文で入り、Esc で全部の行へ写る（#2269）。
    Editing snippet(lsp_settings(true));
    capable(snippet, "int main() {}\nab\ncd\nef", true);
    pressed(snippet, "ggj<C-v>jjIx.");
    answer(snippet, R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a})"}])j");
    pressed(snippet, "<Tab><Esc>");
    expect(body(snippet) == "int main() {}\nx.foo(a)ab\nx.foo(a)cd\nx.foo(a)ef" &&
               !snippet.controller().snippet_active(),
           "a snippet completion in a block INSERT goes in as plain text and Esc copies it");
}

// 穴埋めの場所の中で追加の編集つきの候補を確定しても、穴埋めは続き、場所は足した行の分だけ
// ずれる（編集 1 つずつ・レビュー m1）。
void verify_inside_snippet()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing,
           R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a}, ${2:b})"}])j");
    chosen(editing);
    typed(editing, "q.");
    answer(editing, import_item);
    chosen(editing);
    expect(text_of(editing) == "#include <fake>|int main() {}|x.foo(q.fakeimport, b)" &&
               editing.controller().snippet_active(),
           "the import goes in and the snippet goes on");
    static_cast<void>(
        editing.controller().apply_frame(app::ShiftIndent{core::IndentShift::deeper}));
    expect(drawn(editing) == "b", "Tab still chooses the next field where it moved to");
}

// 行コメント（整形の道のほかの使い手）は、場所の外の編集なので穴埋めを終わらせる（#2258 の決め・
// 編集 1 つずつ写すのは補完の追加の編集だけ・再レビュー m1）。
void verify_comment_ends_snippet()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing,
           R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a}, ${2:b})"}])j");
    chosen(editing);
    expect(editing.controller().snippet_active(), "the snippet has started");
    static_cast<void>(editing.controller().apply_frame(app::ToggleComment{}));
    expect(text_of(editing) == "int main() {}|// x.foo(a, b)" &&
               !editing.controller().snippet_active(),
           "a line comment outside the field ends the snippet");
}

// 名前を最後まで打った後でも、追加の編集を持つ候補の確定は本文を変える（レビュー m2）。
void verify_spelled_out()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, import_item);
    typed(editing, "fakeimport");
    expect(editing.controller().completion_commits(app::CompletionCommitKey::tab),
           "Tab commits a fully typed name that brings an import");
    chosen(editing);
    expect(text_of(editing) == "#include <fake>|int main() {}|x.fakeimport",
           "the commit of the fully typed name applies the import");

    // Vim: 打鍵で開いた面を Ctrl-n で engine へ移し、同じ綴りのまま Tab（engine_confirm_took）。
    Editing vim(lsp_settings(true));
    capable(vim, "int main() {}\nab", true);
    pressed(vim, "Ax.");
    answer(vim, import_item);
    pressed(vim, "fakeimport<C-n><Tab>");
    expect(body(vim) == "#include <fake>\nint main() {}\nabx.fakeimport" &&
               vim.controller().vim_state().mode == core::VimMode::insert,
           "Vim Tab on the same spelling commits the import instead of typing a Tab");

    // 矩形の INSERT では追加の編集が当たらないので、同じ綴りの Tab は Vim へ行く（再レビュー m2）。
    Editing block(lsp_settings(true));
    capable(block, "int main() {}\nab\ncd\nef", true);
    pressed(block, "ggj<C-v>jjIx.");
    answer(block, import_item);
    pressed(block, "fakeimport<C-n><Tab><Esc>");
    expect(body(block) == "int main() {}\nx.fakeimport\tab\nx.fakeimport\tcd\nx.fakeimport\tef",
           "in a block INSERT the same spelling lets Tab through and no import goes in");

    // 打ち始めの面（#2257）: 1 行だけが同じ綴りでも、import が当たる間は面を隠さない（n1）。
    Editing quick(lsp_settings(true, true, true));
    capable(quick, "int main() {}\n", false);
    typed(quick, "f");
    answer(quick, import_item);
    typed(quick, "akeimport");
    expect(quick.controller().frame().completion.has_value() &&
               quick.controller().completion_commits(app::CompletionCommitKey::tab),
           "a typed-start list of the fully typed name stays while it brings an import");
    chosen(quick);
    expect(text_of(quick) == "#include <fake>|int main() {}|fakeimport",
           "the commit from the typed-start list applies the import");
}

// Vim の Ctrl-n の列には字を消す追加の編集（後置の補完）を持つ候補を入れない。挿入だけ（import）
// の候補は残り、暗の確定では当てない（限界・レビュー m4）。
void verify_vim_postfix_list()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\nab", true);
    pressed(editing, "Ax.");
    answer(editing,
           R"([{"label":"if","filterText":"if","insertTextFormat":2,"textEdit":{"range":)" +
               range_json(1, 4, 4) + R"(,"newText":"if ${1:x} {$0}"},"additionalTextEdits":[)" +
               edit_json(1, 2, 4, "") +
               R"(]},{"label":"iffy","insertText":"iffy","additionalTextEdits":[)" +
               edit_json(0, 0, 0, "#i\\n") + "]}]");
    pressed(editing, "i<C-n><Esc>");
    expect(body(editing) == "int main() {}\nabx.iffy",
           "Ctrl-n leaves the postfix item out and the implicit commit keeps the import out");

    // 手で開く Ctrl-n（面が閉じている所から・arrange_vim の外し・n2）。本文の語に `i` で始まる
    // 語を置かない（答えを待つ）。
    Editing by_hand(lsp_settings(true));
    capable(by_hand, "main() {}\nab", true);
    pressed(by_hand, "Ax.<Esc>ai<C-n>");
    answer(by_hand,
           R"([{"label":"if","filterText":"if","insertTextFormat":2,"textEdit":{"range":)" +
               range_json(1, 4, 5) + R"(,"newText":"if ${1:x} {$0}"},"additionalTextEdits":[)" +
               edit_json(1, 2, 4, "") +
               R"(]},{"label":"iffy","insertText":"iffy","additionalTextEdits":[)" +
               edit_json(0, 0, 0, "#i\\n") + "]}]");
    // 答えの面は行を選ばない（#1850）ので、もう 1 回の Ctrl-n で最初の行を選ぶ。
    pressed(by_hand, "<C-n><Esc>");
    expect(body(by_hand) == "main() {}\nabx.iffy",
           "the hand-opened Ctrl-n list leaves the postfix item out too");
}

// Vim の INSERT の打鍵で開いた面（engine へ移していない面）の後置の補完は、Tab・↓ と Ctrl-y・
// 行のクリックで通常モードと同じに当たる（面の行と engine の列の位置が揃う・#2269）。
[[nodiscard]] std::string vim_postfix_answer()
{
    return R"([{"label":"not","filterText":"not","insertText":"!x","textEdit":{"range":)" +
           range_json(1, 4, 4) + R"(,"newText":"!x"},"additionalTextEdits":[)" +
           edit_json(1, 2, 4, "") +
           R"(]},{"label":"if","filterText":"if","insertTextFormat":2,"textEdit":{"range":)" +
           range_json(1, 4, 4) + R"(,"newText":"if ${1:x} {$0}"},"additionalTextEdits":[)" +
           edit_json(1, 2, 4, "") + "]}]";
}

void verify_vim_auto_postfix()
{
    const auto opened = [](Editing &editing)
    {
        capable(editing, "int main() {}\nabx", true);
        pressed(editing, "A.");
        answer(editing, vim_postfix_answer());
    };
    Editing tabbed(lsp_settings(true));
    opened(tabbed);
    expect(tabbed.controller().frame().completion.has_value() &&
               !tabbed.controller().frame().ghost.has_value(),
           "a postfix completion shows no ghost text (the result is not the typed text's tail)");
    pressed(tabbed, "<Tab>");
    expect(body(tabbed) == "int main() {}\nabif x {}" && drawn(tabbed) == "x" &&
               tabbed.controller().vim_state().mode == core::VimMode::insert,
           "Tab on the face opened by typing commits the top postfix row (x. removed, snippet "
           "started)");
    pressed(tabbed, "<Esc>u");
    expect(body(tabbed) == "int main() {}\nabx", "one u takes the postfix commit back");

    Editing stepped(lsp_settings(true));
    opened(stepped);
    static_cast<void>(
        stepped.controller().apply_frame(app::StepCompletion{app::CompletionStep::next}));
    static_cast<void>(
        stepped.controller().apply_frame(app::StepCompletion{app::CompletionStep::next}));
    pressed(stepped, "<C-y>");
    expect(body(stepped) == "int main() {}\nab!x",
           "Down Down Ctrl-y commits the second postfix row");

    Editing clicked(lsp_settings(true));
    opened(clicked);
    static_cast<void>(clicked.controller().apply_frame(app::ChooseCompletion{1}));
    expect(body(clicked) == "int main() {}\nab!x",
           "a click on the second row commits that postfix completion");

    // 確定できない行（textEdit の範囲の頭の字が新しい字の頭に無い）を選んだ Enter は呑まない。
    Editing refused(lsp_settings(true));
    capable(refused, "int main() {}\nabx", true);
    pressed(refused, "A.");
    answer(refused, R"([{"label":"zz","filterText":"zz","textEdit":{"range":)" +
                        range_json(1, 0, 4) + R"(,"newText":"zz"}}])");
    static_cast<void>(
        refused.controller().apply_frame(app::StepCompletion{app::CompletionStep::next}));
    pressed(refused, "<CR>");
    expect(body(refused) == "int main() {}\nabx.\n",
           "Enter on a row that cannot be committed goes on to Vim as a line break");
}

// 穴埋めの最後の番号の場所の中で候補を確定しても穴埋めは続き、次の Tab は `$0` へ進む（import の
// 有無によらない・#2269）。
void verify_last_field_commit()
{
    for (const bool import : {false, true})
    {
        Editing editing(lsp_settings(true));
        capable(editing, "int main() {}\n", false);
        typed(editing, "x.");
        answer(editing, R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a})"}])j");
        chosen(editing);
        typed(editing, "q.");
        // import の無い候補は gopls の形（insertTextFormat=2 の平文・最後の場所 `$0` だけ）。
        answer(editing,
               import
                   ? std::string{import_item}
                   : std::string{R"([{"label":"bar","insertTextFormat":2,"insertText":"bar"}])"});
        chosen(editing);
        const std::string word = import ? "x.foo(q.fakeimport)" : "x.foo(q.bar)";
        expect(editing.controller().snippet_active(),
               "a commit inside the last field keeps the snippet going");
        static_cast<void>(
            editing.controller().apply_frame(app::ShiftIndent{core::IndentShift::deeper}));
        expect(text_of(editing).ends_with(word) && caret_column(editing) == word.size() + 1U &&
                   !editing.controller().snippet_active(),
               "Tab after the commit goes to the final stop after the parenthesis");
    }
}

// 最後でない場所の中の確定（`$0` だけの候補）の後も、Tab は次の場所へ進む（#2269）。
void verify_middle_field_commit()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing,
           R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a}, ${2:b})"}])j");
    chosen(editing);
    typed(editing, "q.");
    answer(editing, R"([{"label":"bar","insertTextFormat":2,"insertText":"bar"}])");
    chosen(editing);
    static_cast<void>(
        editing.controller().apply_frame(app::ShiftIndent{core::IndentShift::deeper}));
    expect(text_of(editing).ends_with("x.foo(q.bar, b)") && drawn(editing) == "b",
           "Tab after a commit in the first field chooses the second field");
}

// 空の最後の場所（gopls の `Sprint(${1:})` の形）で、trigger の字なしに打った語を手で開いた面で
// 確定しても穴埋めは続く（#2269）。
void verify_empty_last_field_commit()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    typed(editing, "x.");
    answer(editing, R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:})"}])j");
    chosen(editing);
    typed(editing, "ba");
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    answer(editing, R"([{"label":"bar","insertTextFormat":2,"insertText":"bar"}])");
    chosen(editing);
    expect(text_of(editing).ends_with("x.foo(bar)") && editing.controller().snippet_active(),
           "a commit in an empty last field keeps the snippet going");
    static_cast<void>(
        editing.controller().apply_frame(app::ShiftIndent{core::IndentShift::deeper}));
    expect(caret_column(editing) == std::string("x.foo(bar)").size() + 1U &&
               !editing.controller().snippet_active(),
           "Tab after it goes to the final stop after the parenthesis");
}

// 追加の編集が当たらない所（矩形の INSERT・録画中と再生）では、字を消す追加の編集を持つ行は確定
// できない行で、Tab は Vim へ行く（`x.!x` の壊れた本文を作らない・#2269 のレビュー m1）。
void verify_vim_postfix_refused()
{
    Editing block(lsp_settings(true));
    capable(block, "int main() {}\nabx\ncdx\nefx", true);
    pressed(block, "ggj<C-v>jj$A.");
    answer(block, vim_postfix_answer());
    pressed(block, "<Tab><Esc>");
    expect(body(block) == "int main() {}\nabx.\t\ncdx.\t\nefx.\t",
           "a block INSERT does not commit a postfix row and Tab is copied to every line");

    Editing recording(lsp_settings(true));
    capable(recording, "int main() {}\nabx\ncdx", true);
    pressed(recording, "kqaA.");
    answer(recording, vim_postfix_answer());
    pressed(recording, "<Tab><Esc>q");
    expect(body(recording) == "int main() {}\nabx.\t\ncdx",
           "while recording a postfix row is not committed and Tab goes to Vim");
    pressed(recording, "j@a");
    expect(body(recording) == "int main() {}\nabx.\t\ncdx.\t",
           "the replay types the same text as the recording");
}

// 画面の頭より上に行を足す追加の編集は、頭の行をその行数だけ送って見ている本文を動かさない（キャ
// レットは画面の同じ高さ）。undo と redo でも同じ（#2269）。
void view_kept_in(bool vim)
{
    std::string lines = "int main() {}\n";
    for (int index = 0; index < 20; ++index)
    {
        lines += "l\n";
    }
    {
        Editing editing(lsp_settings(true));
        capable(editing, lines, vim);
        const auto top = [&editing] { return editing.controller().frame().first_visible.value; };
        if (vim)
        {
            pressed(editing, "ox.");
        }
        else
        {
            typed(editing, "x.");
        }
        answer(editing, import_item);
        const std::size_t before = top();
        const std::size_t row = caret_line(editing) - before;
        if (vim)
        {
            pressed(editing, "<Tab>");
        }
        else
        {
            chosen(editing);
        }
        expect(before > 1U && top() == before + 1U && caret_line(editing) - top() == row,
               "the import above the window moves the top line with it and the caret stays");
        if (!vim)
        {
            undone(editing);
            expect(top() == before, "undo moves the top line back");
            applied(editing.controller(), app::HistoryAction{core::HistoryDirection::redo});
            expect(top() == before + 1U, "redo moves the top line again");
        }
    }
}

// 行をまたぐ範囲の追加の編集（文字 0 から文字 0）。
[[nodiscard]] std::string lines_edit_json(std::size_t first, std::size_t first_character,
                                          std::size_t last, std::size_t last_character)
{
    return R"({"range":{"start":{"line":)" + std::to_string(first) + R"(,"character":)" +
           std::to_string(first_character) + R"(},"end":{"line":)" + std::to_string(last) +
           R"(,"character":)" + std::to_string(last_character) + R"(}},"newText":""})";
}

// 41 行の文書の 20 行目（文書の終わりから上がったので窓の頭の行）で `x.` を打ち、answer_of(頭の行)
// の候補を確定して、前と後の頭の行を返す（窓の下に行が残るので、行が減っても窓は詰めない）。
template <typename Answer>
[[nodiscard]] std::pair<std::size_t, std::size_t> top_around(Answer answer_of)
{
    std::string lines = "int main() {}\n";
    for (int index = 0; index < 40; ++index)
    {
        lines += "l\n";
    }
    Editing editing(lsp_settings(true));
    capable(editing, lines, false);
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{20}, core::Column{2}},
                            core::SelectionAnchoring::collapse});
    typed(editing, "x.");
    const std::size_t before = editing.controller().frame().first_visible.value;
    answer(editing, answer_of(before));
    chosen(editing);
    return {before, editing.controller().frame().first_visible.value};
}

// 送らない側と行が減る側（#2269 のレビュー m3）:
// 頭の行より下の行を消す編集では頭は動かない・頭より上 の 2 行を消すと頭は 2
// 行上がる・頭の行の行頭が消える編集では前の行の途中へ寄って頭は 1 行上がる。
void verify_view_kept_sides()
{
    // 頭より下の行を 1 つ消す（足すとキャレットが窓の下へ出て追従が送るので、減らす側で見る）。
    const auto below =
        top_around([](std::size_t top)
                   { return item_with("[" + lines_edit_json(top, 0, top + 1U, 0) + "]"); });
    expect(below.second == below.first, "an edit below the top line leaves the top line");
    const auto removed = top_around([](std::size_t /*top*/)
                                    { return item_with("[" + lines_edit_json(2, 0, 4, 0) + "]"); });
    expect(removed.second + 2U == removed.first,
           "removing two lines above the top line moves the top line up by two");
    const auto merged =
        top_around([](std::size_t top)
                   { return item_with("[" + lines_edit_json(top - 2U, 1, top - 1U, 1) + "]"); });
    expect(merged.second + 1U == merged.first,
           "an edit that removes the start of the top line puts the top on the line before");
}

// 折り返した行の途中（画面行 2）から見ているとき、頭より上の行を消しても頭の画面行は残る。
void verify_view_kept_wrapped()
{
    std::string lines = "int main() {}\n";
    for (int index = 2; index <= 16; ++index)
    {
        lines += (index == 10 ? std::string(200, 'w') : std::string("l")) + "\n";
    }
    Editing editing(lsp_settings(true));
    capable(editing, lines, false);
    applied(editing.controller(), app::VisibleLines{6, core::TextViewGeometry{400, 20, 96}});
    applied(editing.controller(),
            app::PlaceCaret{core::TextPosition{core::LineNumber{13}, core::Column{2}},
                            core::SelectionAnchoring::collapse});
    const auto row_of = [](std::size_t line, std::int64_t row)
    { return static_cast<std::int64_t>(line - 1U) + (line > 10U ? 4 : 0) + row; };
    const auto top_row = [&editing]
    {
        const auto frame = editing.controller().frame();
        return std::pair{frame.first_visible.value,
                         frame.lines.empty() ? std::int64_t{0} : -frame.lines.front().screen_row};
    };
    const auto [line, row] = top_row();
    applied(editing.controller(),
            app::ScrollLines{static_cast<std::int32_t>(row_of(10, 2) - row_of(line, row))});
    expect(top_row() == std::pair{std::size_t{10}, std::int64_t{2}},
           "the window starts at the third screen row of the wrapped line");
    typed(editing, "x.");
    answer(editing, item_with("[" + lines_edit_json(1, 0, 3, 0) + "]"));
    chosen(editing);
    expect(top_row() == std::pair{std::size_t{8}, std::int64_t{2}} &&
               text_of(editing).find("lx.fakeimport") != std::string::npos,
           "removing two lines above keeps the screen row of the wrapped top line");
}

void verify_view_kept()
{
    view_kept_in(false);
    view_kept_in(true);
    verify_view_kept_sides();
    verify_view_kept_wrapped();
}

// 2 枠で同じ文書: もう 1 つの枠のキャレットは足した行の分だけ下へずれる。
void verify_split()
{
    Editing editing(lsp_settings(true));
    capable(editing, "int main() {}\n", false);
    static_cast<void>(
        editing.controller().apply_frame(app::SplitPane{core::SplitLayout::vertical}));
    static_cast<void>(editing.controller().apply_frame(app::SwitchPane{}));
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::document_start, core::SelectionAnchoring::collapse});
    applied(editing.controller(),
            app::MoveCaret{core::CaretMotion::next_word, core::SelectionAnchoring::collapse});
    static_cast<void>(editing.controller().apply_frame(app::SwitchPane{}));
    typed(editing, "x.");
    answer(editing, import_item);
    chosen(editing);
    expect(text_of(editing) == "#include <fake>|int main() {}|x.fakeimport",
           "the commit applies in the active pane");
    static_cast<void>(editing.controller().apply_frame(app::SwitchPane{}));
    expect(caret_line(editing) == 2U && caret_column(editing) == 5U,
           "the other pane's caret follows the import down one line");
}
} // namespace

namespace
{
// 場所の無いスニペットの形（insertTextFormat=2 の平文）の確定も追加の編集を当て、穴埋めは始め
// ない。Vim の穴埋めの場所の中の確定（場所へ着く道が INSERT を切った後）も import を当てて続く。
void verify_plain_snippet_and_vim_field()
{
    Editing plain(lsp_settings(true));
    capable(plain, "int main() {}\n", false);
    typed(plain, "x.");
    answer(plain, R"([{"label":"fakeimport","insertTextFormat":2,"insertText":"fakeimport",)"
                  R"("additionalTextEdits":[)" +
                      edit_json(0, 0, 0, "#include <fake>\\n") + "]}]");
    chosen(plain);
    expect(text_of(plain) == "#include <fake>|int main() {}|x.fakeimport" &&
               !plain.controller().snippet_active() &&
               caret_column(plain) == std::string("x.fakeimport").size() + 1U,
           "a snippet-format item with no stops applies its import and starts no fields");
    Editing vim(lsp_settings(true));
    capable(vim, "int main() {}\n", true);
    pressed(vim, "ox.");
    answer(vim, R"j([{"label":"foo","insertTextFormat":2,"insertText":"foo(${1:a}, ${2:b})"}])j");
    pressed(vim, "<Tab>q.");
    answer(vim, import_item);
    pressed(vim, "<Tab>");
    expect(body(vim) == "#include <fake>\nint main() {}\nx.foo(q.fakeimport, b)\n" &&
               vim.controller().snippet_active(),
           "a Vim commit with an import inside a field applies it and the fields go on");
}
} // namespace

void verify_completion_edit_plan()
{
    verify_plan_after_main();
    verify_plan_shapes();
    verify_plan_units();
    verify_plan_reading();
}

void verify_completion_additional_edits()
{
    verify_import_before();
    verify_postfix_with_snippet();
    verify_after_and_several();
    verify_refused_answers();
    verify_newlines_and_units();
    verify_switch_off();
    verify_vim();
    verify_vim_block();
    verify_inside_snippet();
    verify_comment_ends_snippet();
    verify_spelled_out();
    verify_vim_postfix_list();
    verify_vim_auto_postfix();
    verify_vim_postfix_refused();
    verify_view_kept();
    verify_last_field_commit();
    verify_empty_last_field_commit();
    verify_middle_field_commit();
    verify_split();
    verify_plain_snippet_and_vim_field();
}
} // namespace nenenib::tests
