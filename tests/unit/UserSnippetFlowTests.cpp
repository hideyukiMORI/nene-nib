// 契約 --user-snippets の application の側（#2264・ADR 0205 の決定 2・5・7〜9）。読みを頼むのは
// 補完の面を最初に開くときと F1 の「スニペットを読み直す」だけ（打鍵・Tab は頼まない）、手で開いた
// 面の候補と確定（変数の値つき）、prefix ＋ Tab（通常モードの snippettab・Vim の snippettabvim・
// 録画中は展開しない・読んだ物が無ければ今までどおりの字下げ）、壊れたファイルの知らせ、フォルダを
// 開く頼み。替え玉 ScriptedSnippets だけを使い、ファイルもシェルも触らない。
#include "ChooseCompletion.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionRowView.hpp"
#include "CompletionSource.hpp"
#include "CompletionView.hpp"
#include "ComposeText.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "FirstFramePresented.hpp"
#include "HistoryAction.hpp"
#include "HistoryDirection.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "OpenSnippetFolder.hpp"
#include "ReloadSnippets.hpp"
#include "SaveDocument.hpp"
#include "Scopes.hpp"
#include "SelectAll.hpp"
#include "SelectEditMode.hpp"
#include "ShiftIndent.hpp"
#include "SnippetFolderFailure.hpp"
#include "StepCompletion.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetLimits.hpp"
#include "UserSnippetProblem.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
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

constexpr std::string_view source_path = "C:\\work\\tool.py";

[[nodiscard]] core::UserSnippetBook python_book()
{
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{"python.json", std::string(R"j({
  "Log": {"prefix": "log", "body": "print(\"${TM_FILENAME_BASE}\", ${1:value})$0",
          "description": "print with the file name"},
  // JSONC のコメント
  "Main": {"prefix": ["main"], "body": ["def main():", "\tpass"]},
  "For": {"prefix": "for", "body": "FOR"},
  "ForEach": {"prefix": "forEach", "body": "EACH"},
  "Twice": {"prefix": "for", "body": "SECOND"},
})j")});
    sources.push_back(core::UserSnippetSource{
        "web.code-snippets",
        std::string(R"j({"Js": {"prefix": "jsonly", "body": "x", "scope": "javascript"}})j")});
    return core::user_snippet_book(sources);
}

[[nodiscard]] SettingsReading settings_with(bool tab, bool tab_vim)
{
    auto settings = core::default_editor_settings();
    settings = core::feature_set(std::move(settings), core::EditorFeature::snippet_tab, tab);
    settings =
        core::feature_set(std::move(settings), core::EditorFeature::snippet_tab_vim, tab_vim);
    return SettingsReading{std::optional<core::EditorSettings>{std::move(settings)}};
}

void opened(Editing &editing, std::string_view text)
{
    editing.files().hold_at(std::string(source_path), Bytes{std::string(text)});
    applied(editing.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    static_cast<void>(editing.controller().apply(app::VisibleLines{6}));
}

void typed(Editing &editing, std::string_view text)
{
    for (const char byte : text)
    {
        static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string(1, byte)}));
    }
}

void tab(Editing &editing)
{
    static_cast<void>(
        editing.controller().apply_frame(app::ShiftIndent{core::IndentShift::deeper}));
}

void pressed(Editing &editing, std::string_view keys)
{
    for (const core::VimKey &key : vim_keys_of(keys))
    {
        static_cast<void>(editing.controller().apply_frame(app::VimKeyPress{key}));
    }
}

[[nodiscard]] std::string text_of(Editing &editing)
{
    return applied(editing.controller(), app::WorkCompleted{});
}

[[nodiscard]] std::string message_of(Editing &editing)
{
    const app::EditorFrame frame = editing.controller().frame();
    return frame.command_message.has_value() ? std::string(frame.command_message.value().text())
                                             : std::string{};
}

// 面を手で開いてから閉じ、届いた読みを採る（読みは面を最初に開くときの 1 回）。
void read_through_panel(Editing &editing, core::UserSnippetBook book)
{
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    editing.snippets().serve(std::move(book));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
}

// 打鍵と Tab は読みを頼まない。面を最初に開いたときに 1 回だけ頼み、2 回目は頼まない。
void verify_read_timing()
{
    Editing editing;
    opened(editing, "");
    typed(editing, "log");
    tab(editing);
    expect(editing.snippets().touches() == 0 && text_of(editing) != "log",
           "typing and Tab before any read do not touch the snippet folder and Tab indents");
    Editing panel;
    opened(panel, "");
    typed(panel, "lo");
    static_cast<void>(panel.controller().apply_frame(app::OpenCompletion{}));
    expect(panel.snippets().requests() == 1, "the first hand-opened panel asks for one read");
    panel.snippets().serve(python_book());
    static_cast<void>(panel.controller().apply_frame(app::WorkCompleted{}));
    static_cast<void>(panel.controller().apply_frame(app::OpenCompletion{}));
    const app::EditorFrame frame = panel.controller().frame();
    const auto view = frame.completion;
    expect(panel.snippets().requests() == 1 && view.has_value() && view.value().rows.size() == 1 &&
               view.value().rows.front().label == "log" &&
               view.value().rows.front().source == core::CompletionSource::user_snippet &&
               view.value().rows.front().detail == "print with the file name",
           "the panel opened after the read offers the python snippet once and reads no more");
    static_cast<void>(panel.controller().apply_frame(app::ChooseCompletion{}));
    expect(text_of(panel) == "print(\"tool\", value)" && panel.controller().snippet_active(),
           "choosing the snippet puts in the file name variable and selects the first field");
}

// 最初の frame の後に 1 回読む（#2273）。届く前の Tab は字下げ、届いた後は面を開かずに展開する。
// 2 回目の合図（device の差し替えの後の frame は窓が送らないが、送られても）で頼み直さない。
void verify_read_after_first_frame()
{
    Editing editing;
    opened(editing, "");
    expect(editing.snippets().touches() == 0, "nothing is read before the first frame");
    applied(editing.controller(), app::FirstFramePresented{});
    expect(editing.snippets().requests() == 1, "the first frame asks for one read");
    typed(editing, "main");
    tab(editing);
    expect(text_of(editing) == "main\t" && editing.snippets().requests() == 1,
           "Tab before the read arrives indents and asks nothing more");
    editing.snippets().serve(python_book());
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    typed(editing, "\nmain");
    tab(editing);
    applied(editing.controller(), app::FirstFramePresented{});
    expect(text_of(editing) == "main\t|def main():|\tpass" && editing.snippets().requests() == 1,
           "after the read Tab expands without a panel and a later signal reads no more");
}

// 両方のスイッチがオフなら起動では読まない。打鍵でも読まず、スイッチをオンにした意図で 1 回読む。
void verify_read_when_switched_on()
{
    Editing editing(settings_with(false, false));
    opened(editing, "");
    applied(editing.controller(), app::FirstFramePresented{});
    typed(editing, "main");
    tab(editing);
    expect(editing.snippets().touches() == 0,
           "with both switches off neither the first frame nor typing reads");
    static_cast<void>(run_ex(editing.controller(), "set snippettabvim"));
    expect(editing.snippets().requests() == 1, "turning a switch on asks for one read");
    static_cast<void>(run_ex(editing.controller(), "set snippettab"));
    expect(editing.snippets().requests() == 1, "a second switch reads no more");
}

// 通常モードの prefix ＋ Tab と、スイッチ snippettab。
void verify_ordinary_tab()
{
    Editing editing;
    opened(editing, "");
    read_through_panel(editing, python_book());
    typed(editing, "main");
    tab(editing);
    expect(text_of(editing) == "def main():|\tpass" && !editing.controller().snippet_active(),
           "Tab after an exact prefix expands the snippet");
    typed(editing, " jsonly");
    tab(editing);
    expect(text_of(editing) != "def main():|\tpass x" &&
               text_of(editing).starts_with("def main():|\tpass jsonly"),
           "a snippet of another language does not expand and Tab indents as before");
    Editing off(settings_with(false, false));
    opened(off, "");
    read_through_panel(off, python_book());
    typed(off, "main");
    tab(off);
    expect(text_of(off) != "def main():|\tpass" && text_of(off).starts_with("main") &&
               text_of(off) != "main",
           "with snippettab off Tab indents as before");
    Editing empty;
    opened(empty, "");
    read_through_panel(empty, core::UserSnippetBook{});
    typed(empty, "main");
    tab(empty);
    expect(text_of(empty).starts_with("main") && text_of(empty) != "main" &&
               empty.snippets().requests() == 1,
           "an empty read keeps Tab as indent and asks no more");
}

// Vim の INSERT は snippettabvim がオンのときだけ。録画中は展開しない。
void verify_vim_tab()
{
    Editing off;
    opened(off, "");
    read_through_panel(off, python_book());
    applied(off.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(off, "imain<Tab>");
    expect(vim_body(off.controller().frame()) == "main\t",
           "with snippettabvim off (the default) Tab in INSERT stays a tab");
    Editing on(settings_with(true, true));
    opened(on, "");
    read_through_panel(on, python_book());
    applied(on.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(on, "imain<Tab>");
    expect(vim_body(on.controller().frame()) == "def main():\n\tpass",
           "with snippettabvim on Tab in INSERT expands the prefix");
    Editing recording(settings_with(true, true));
    opened(recording, "");
    read_through_panel(recording, python_book());
    applied(recording.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(recording, "qaimain<Tab><Esc>q");
    expect(vim_body(recording.controller().frame()) == "main\t",
           "while a macro records Tab is not expanded");
    Editing block(settings_with(true, true));
    opened(block, "a\nb\nc");
    read_through_panel(block, python_book());
    applied(block.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(block, "gg<C-v>jjImain<Tab><Esc>");
    expect(vim_body(block.controller().frame()) == "main\ta\nmain\tb\nmain\tc",
           "in a block INSERT Tab is not expanded and Esc copies the tab to every line");
}

// 壊れたファイルの知らせ・読み直し・フォルダを開く頼み。
void verify_notices_and_reload()
{
    Editing editing;
    opened(editing, "");
    std::vector<core::UserSnippetSource> broken;
    broken.push_back(core::UserSnippetSource{"bad.json", std::string("{")});
    broken.push_back(core::UserSnippetSource{"worse.json", std::string("[]")});
    read_through_panel(editing, core::user_snippet_book(broken));
    expect(message_of(editing).find("bad.json") != std::string::npos,
           "a broken file gives a notice that names it");
    applied(editing.controller(), app::ReloadSnippets{});
    expect(editing.snippets().requests() == 2, "reloading asks for a new read");
    editing.snippets().serve(python_book());
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    expect(message_of(editing).find('6') != std::string::npos,
           "a clean reload tells how many snippets were read");
    applied(editing.controller(), app::OpenSnippetFolder{});
    editing.snippets().serve_opened(std::unexpected(app::SnippetFolderFailure::failed));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    expect(editing.snippets().opens() == 1 && editing.snippets().opened_collects() == 1 &&
               !message_of(editing).empty(),
           "opening the folder is asked once and a failure is told");
}
// 読んだ後の Editing（通常モード・本文 "x"・キャレットは頭）。
void ready(Editing &editing)
{
    opened(editing, "");
    read_through_panel(editing, python_book());
}

[[nodiscard]] bool expanded(Editing &editing)
{
    return text_of(editing).starts_with("def main():");
}

// 1 行目が打った語と同じスニペット（面の字は 1 行目の下見）も、面が出ている間の Tab と Enter は
// 確定する（2 回目のレビュー m1・snippettab がオフでも）。
void verify_same_first_line()
{
    Editing editing(settings_with(false, false));
    opened(editing, "");
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{
        "python.json",
        std::string(R"j({"Else": {"prefix": "else", "body": ["else", "{", "\t$0", "}"]}})j")});
    read_through_panel(editing, core::user_snippet_book(sources));
    typed(editing, "else");
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    expect(editing.controller().completion_commits(app::CompletionCommitKey::tab) &&
               editing.controller().completion_commits(app::CompletionCommitKey::enter),
           "a snippet whose first line is the typed word still commits on Tab and Enter");
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(text_of(editing) == "else|{|\t|}", "the commit puts in the whole body");
}

// ex の後に「main」＋ Tab で展開した本文（行頭の Tab の写し・2 回目のレビュー M1）。
[[nodiscard]] std::string expanded_with(std::string_view ex)
{
    Editing editing;
    ready(editing);
    static_cast<void>(run_ex(editing.controller(), std::string(ex)));
    typed(editing, "main");
    tab(editing);
    return text_of(editing);
}

// 通常モードの Tab を止める条件（#2264 のレビュー m4）。どれも「main」の後の Tab が展開しない。
void verify_ordinary_stops()
{
    Editing selected;
    ready(selected);
    typed(selected, "main");
    applied(selected.controller(), app::SelectAll{});
    tab(selected);
    expect(!expanded(selected), "a selection keeps Tab as indent");
    Editing panel;
    ready(panel);
    typed(panel, "mainly\nmain");
    static_cast<void>(panel.controller().apply_frame(app::OpenCompletion{}));
    static_cast<void>(
        panel.controller().apply_frame(app::StepCompletion{app::CompletionStep::next}));
    // 窓の Tab の道（commit_completion）: 確定が本文を変えるなら面が鍵を受ける。
    expect(panel.controller().completion_commits(app::CompletionCommitKey::tab),
           "a shown completion list with another row chosen takes Tab");
    static_cast<void>(panel.controller().apply_frame(app::ChooseCompletion{}));
    expect(text_of(panel) == "mainly|mainly",
           "the chosen row is inserted, not the snippet behind the prefix");
    Editing composing;
    ready(composing);
    typed(composing, "main");
    applied(composing.controller(), app::ComposeText{composed_of("あ", {}, 0)});
    tab(composing);
    expect(!expanded(composing), "an IME composition keeps Tab as before");
    Editing grid;
    ready(grid);
    static_cast<void>(run_ex(grid.controller(), "set display=grid"));
    typed(grid, "main");
    tab(grid);
    expect(!expanded(grid), "the grid display keeps Tab as before");
    Editing back;
    ready(back);
    typed(back, "main");
    static_cast<void>(
        back.controller().apply_frame(app::ShiftIndent{core::IndentShift::shallower}));
    expect(text_of(back) == "main", "Shift+Tab does not expand");
    Editing field;
    ready(field);
    typed(field, "log");
    tab(field);
    typed(field, "main");
    tab(field);
    expect(text_of(field) == "print(\"tool\", main)" && !field.controller().snippet_active(),
           "inside the fields Tab walks the fields before any prefix");
}

// 展開の undo・語の境・同じ prefix・CRLF の文書・字下げの 1 段（#2264 のレビュー m4・n1）。
void verify_ordinary_details()
{
    Editing editing;
    ready(editing);
    typed(editing, "main");
    tab(editing);
    applied(editing.controller(), app::HistoryAction{core::HistoryDirection::undo});
    expect(text_of(editing) == "main" &&
               editing.controller().frame().caret.position.column.value == 5U,
           "one undo goes back to the prefix with the caret after it");
    Editing words;
    ready(words);
    typed(words, "forEach");
    tab(words);
    typed(words, " for");
    tab(words);
    expect(text_of(words) == "EACH FOR",
           "the whole word picks forEach over for and the first of two equal prefixes wins");
    Editing crlf;
    crlf.files().hold_at(std::string(source_path), Bytes{std::string("x\r\n")});
    applied(crlf.controller(), app::OpenDocument{core::FilePath::parse(source_path).value()});
    read_through_panel(crlf, python_book());
    typed(crlf, "main");
    tab(crlf);
    applied(crlf.controller(), app::SaveDocument{core::FilePath::parse(source_path).value(),
                                                 core::TextEncoding::utf8});
    expect(crlf.files().written() == "def main():\r\n\tpassx\r\n",
           "a CRLF document gets CRLF line ends in the snippet");
    expect(expanded_with("set sw=4 et") == "def main():|    pass" &&
               expanded_with("set sw=0 et") == "def main():|        pass" &&
               expanded_with("set sw=0 noet") == "def main():|\tpass" &&
               expanded_with("set sw=2 et") == "def main():|  pass",
           "a leading tab of the body becomes one indent step (tabstop when shiftwidth is 0)");
}

// `$TM_LINE_NUMBER` は 1 から・`$TM_LINE_INDEX` は 0 から数える（VS Code と同じ・#2269）。
void verify_line_variables()
{
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{
        "python.json",
        std::string(
            R"j({"Lines": {"prefix": "ln", "body": "${TM_LINE_NUMBER}:${TM_LINE_INDEX}"}})j")});
    Editing editing;
    opened(editing, "");
    read_through_panel(editing, core::user_snippet_book(sources));
    typed(editing, "ln");
    tab(editing);
    static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string("\n\nln")}));
    tab(editing);
    expect(text_of(editing) == "1:0||3:2",
           "the first line is number 1 and index 0, the third is 3 and 2");
}

// Vim の INSERT の Tab を止める条件（m4）: `map` の待ち・再生。
void verify_vim_stops()
{
    Editing mapped(settings_with(true, true));
    ready(mapped);
    applied(mapped.controller(), app::SelectEditMode{core::EditMode::vim});
    static_cast<void>(run_ex(mapped.controller(), "imap jk <Esc>"));
    pressed(mapped, "imainj<Tab>");
    expect(vim_body(mapped.controller().frame()) == "mainj\t", "a pending map keeps Tab as a tab");
    Editing replay(settings_with(true, true));
    ready(replay);
    applied(replay.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(replay, "qaimain<Tab><Esc>qo<Esc>@a");
    expect(vim_body(replay.controller().frame()) == "main\t\nmain\t",
           "a replayed macro does not expand");
}

// 知らせは読んだときの 1 回だけ・読みの途中の読み直しは古い結果を捨てる・フォルダの頼みの数
// （#2264 のレビュー m6）。
void verify_notice_once_and_rereading()
{
    Editing editing;
    opened(editing, "");
    std::vector<core::UserSnippetSource> broken;
    broken.push_back(core::UserSnippetSource{"bad.json", std::string("{")});
    read_through_panel(editing, core::user_snippet_book(broken));
    applied(editing.controller(), app::InsertText{"a"});
    static_cast<void>(editing.controller().apply_frame(app::OpenCompletion{}));
    expect(message_of(editing).find("bad.json") == std::string::npos &&
               editing.snippets().requests() == 1,
           "opening the panel again neither reads nor repeats the notice");
    Editing again;
    opened(again, "");
    static_cast<void>(again.controller().apply_frame(app::OpenCompletion{}));
    applied(again.controller(), app::ReloadSnippets{});
    expect(again.snippets().requests() == 1, "a reload during the read waits for it");
    again.snippets().serve(core::UserSnippetBook{});
    static_cast<void>(again.controller().apply_frame(app::WorkCompleted{}));
    expect(again.snippets().requests() == 2, "the old result is dropped and one more read goes");
    again.snippets().serve(python_book());
    static_cast<void>(again.controller().apply_frame(app::WorkCompleted{}));
    typed(again, "main");
    tab(again);
    expect(expanded(again), "the second read is the one kept");
    Editing folder;
    opened(folder, "");
    applied(folder.controller(), app::OpenSnippetFolder{});
    applied(folder.controller(), app::OpenSnippetFolder{});
    folder.snippets().serve_opened({});
    folder.snippets().serve_opened({});
    static_cast<void>(folder.controller().apply_frame(app::WorkCompleted{}));
    const std::size_t collected = folder.snippets().opened_collects();
    static_cast<void>(folder.controller().apply_frame(app::WorkCompleted{}));
    expect(folder.snippets().opens() == 2 && collected == 1 &&
               folder.snippets().opened_collects() == 1 && message_of(folder).empty(),
           "two folder requests are collected together and then the port is left alone");
}

// 読んだ sources の知らせの 1 行（英語の表で読む）。
[[nodiscard]] std::string notice_of(std::vector<core::UserSnippetSource> sources)
{
    Editing editing;
    opened(editing, "");
    static_cast<void>(run_ex(editing.controller(), "set language=en"));
    read_through_panel(editing, core::user_snippet_book(sources));
    return message_of(editing);
}

[[nodiscard]] core::UserSnippetSource failed_source(std::string name,
                                                    core::UserSnippetProblem problem)
{
    return core::UserSnippetSource{std::move(name), std::unexpected(problem)};
}

// 知らせの文は断りの種類ごとに 1 つで、{1} は上限の大きさ・飛ばした数・上限の数（決定 5）。
void verify_notice_texts()
{
    expect(notice_of({failed_source("u.json", core::UserSnippetProblem::unreadable)}) ==
               "Cannot read the snippet file u.json",
           "an unreadable file is named");
    expect(notice_of({failed_source("big.json", core::UserSnippetProblem::too_large)}) ==
               "The snippet file big.json is larger than 1 MiB and was not read",
           "a file over the size limit names the limit");
    expect(notice_of({core::UserSnippetSource{"b.json", std::string("{")}}) ==
               "The snippet file b.json is not valid JSON and was skipped",
           "a file that is not JSON is told");
    expect(notice_of({core::UserSnippetSource{"o.json", std::string("[]")}}) ==
               "The snippet file o.json is not a JSON object and was skipped",
           "a file that is not an object is told");
    expect(notice_of({core::UserSnippetSource{"s.json", std::string(R"j({"a": 1, "b": 2})j")}}) ==
               "2 entries in the snippet file s.json have the wrong shape and were skipped",
           "skipped entries are counted");
    std::vector<core::UserSnippetSource> files;
    for (std::size_t index = 0; index <= core::user_snippet_file_limit; ++index)
    {
        files.push_back(core::UserSnippetSource{"f" + std::to_string(index) + ".json", "{}"});
    }
    expect(notice_of(files) ==
               "More than 64 snippet files; f64.json and the files after it were not read",
           "too many files names the first file not read and the file limit");
    std::string items = "{";
    for (std::size_t index = 0; index <= core::user_snippet_limit; ++index)
    {
        items += (index > 0 ? ",\"s" : "\"s") + std::to_string(index) +
                 "\": {\"prefix\": \"p\", \"body\": \"b\"}";
    }
    items += "}";
    expect(notice_of({core::UserSnippetSource{"many.json", items}}) ==
               "More than 2048 snippets; the rest from many.json on were not read",
           "too many snippets names the file and the snippet limit");
    expect(notice_of({failed_source("u.json", core::UserSnippetProblem::unreadable),
                      core::UserSnippetSource{"b.json", std::string("{")},
                      core::UserSnippetSource{"o.json", std::string("[]")}}) ==
               "Cannot read the snippet file u.json (2 more)",
           "several notices show the first and how many more");
    expect(notice_of({failed_source("a\tb.json", core::UserSnippetProblem::unreadable)}) ==
               "Cannot read the snippet file ?",
           "a file name that cannot be shown stands as a question mark");
}

// 本体が変数だけのスニペットを v ＋ Tab で入れた本文（path が無ければ無題の文書）。
[[nodiscard]] std::string variables_at(std::optional<std::string_view> path,
                                       std::string_view before)
{
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(core::UserSnippetSource{
        "all.code-snippets",
        std::string(R"j({"Vars": {"prefix": "v", "body": "[${TM_FILENAME}|${TM_FILENAME_BASE}|)j"
                    R"j(${TM_DIRECTORY}|${TM_FILEPATH}|${TM_CURRENT_LINE}]"}})j")});
    Editing editing;
    if (path.has_value())
    {
        editing.files().hold_at(std::string(path.value()), Bytes{std::string{}});
        applied(editing.controller(),
                app::OpenDocument{core::FilePath::parse(path.value()).value()});
    }
    static_cast<void>(editing.controller().apply(app::VisibleLines{6}));
    read_through_panel(editing, core::user_snippet_book(sources));
    static_cast<void>(editing.controller().apply_frame(app::InsertText{std::string(before)}));
    typed(editing, "v");
    tab(editing);
    return text_of(editing);
}

// 決定 6 の変数: 無題の文書は空・根の直下は区切りを残す・拡張子の無い名前はそのまま・長すぎる行は空。
void verify_variable_values()
{
    expect(variables_at(std::nullopt, "") == "[||||v]",
           "an untitled document has empty path variables and the current line");
    expect(variables_at("C:\\a.py", "") == "[a.py|a|C:\\|C:\\a.py|v]",
           "a file at the root keeps the separator of the directory");
    expect(variables_at("C:\\work\\Makefile", "") ==
               "[Makefile|Makefile|C:\\work|C:\\work\\Makefile|v]",
           "a name without an extension is its own base name");
    expect(variables_at("C:\\work\\.env", "") == "[.env|.env|C:\\work|C:\\work\\.env|v]",
           "a leading dot is not an extension");
    const std::string long_line(core::user_snippet_body_bytes + 1U, 'x');
    const std::string shown = variables_at("C:\\work\\long.py", long_line + " ");
    expect(shown.ends_with(" [long.py|long|C:\\work|C:\\work\\long.py|]"),
           "a current line longer than the body limit is left empty");
}

// 読んだ後に Vim へ切り替えた Editing（本文 text・スイッチは tab_vim）。
void vim_ready(Editing &editing, std::string_view text)
{
    opened(editing, text);
    read_through_panel(editing, python_book());
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
}

// Vim の Tab を止める条件の残り: NORMAL の Tab・粒だけがオン・Ctrl-n の補完の間・Ctrl-r の待ち。
void verify_vim_more_stops()
{
    Editing normal(settings_with(true, true));
    vim_ready(normal, "main");
    pressed(normal, "$<Tab>");
    expect(vim_body(normal.controller().frame()) == "main",
           "Tab in NORMAL after a prefix is not an expansion");
    Editing sparks(settings_with(true, false));
    opened(sparks, "");
    static_cast<void>(run_ex(sparks.controller(), "set caretsparks"));
    read_through_panel(sparks, python_book());
    applied(sparks.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(sparks, "imain<Tab>");
    expect(vim_body(sparks.controller().frame()) == "main\t",
           "with caret sparks on and snippettabvim off Tab in INSERT stays a tab");
    Editing words(settings_with(true, true));
    vim_ready(words, "main");
    pressed(words, "omai<C-n><Tab>");
    expect(vim_body(words.controller().frame()) == "main\nmain\t",
           "while the Ctrl-n completion is active Tab is not expanded");
    Editing waiting(settings_with(true, true));
    vim_ready(waiting, "");
    pressed(waiting, "imain<C-r><Tab>");
    expect(vim_body(waiting.controller().frame()) == "main",
           "the Tab that Ctrl-r waits for is not an expansion and names no register");
    Editing composing(settings_with(true, true));
    vim_ready(composing, "");
    pressed(composing, "imain");
    applied(composing.controller(), app::ComposeText{composed_of("あ", {}, 0)});
    pressed(composing, "<Tab>");
    expect(vim_body(composing.controller().frame()) == "main\t",
           "while the IME composes Tab in INSERT is not an expansion");
    Editing offered(settings_with(true, true));
    vim_ready(offered, "mainly\n");
    pressed(offered, "Gima<C-n>");
    const auto view = offered.controller().frame().completion;
    expect(view.has_value() && !view.value().rows.empty() &&
               std::ranges::none_of(view.value().rows,
                                    [](const app::CompletionRowView &row) {
                                        return row.source == core::CompletionSource::user_snippet;
                                    }),
           "the Vim Ctrl-n list offers no snippet of one's own");
}

// 通常モードの Tab の残り: 行頭（語が無い）・Vim の INSERT の ShiftIndent。
void verify_ordinary_more_stops()
{
    Editing start;
    ready(start);
    tab(start);
    expect(text_of(start) == "\t", "Tab with no word before the caret indents");
    Editing vim;
    ready(vim);
    applied(vim.controller(), app::SelectEditMode{core::EditMode::vim});
    pressed(vim, "imain");
    tab(vim);
    expect(vim_body(vim.controller().frame()) == "main\t",
           "the ordinary Tab path does not expand in Vim mode");
}

// 穴埋めの途中で穴埋めが Tab を取らなかったとき（通常モードの変換中・Vim の `map` の待ち）も、場所
// の中の語を prefix として展開しない。
void verify_stops_inside_fields()
{
    Editing composing;
    ready(composing);
    typed(composing, "log");
    tab(composing);
    typed(composing, "main");
    applied(composing.controller(), app::ComposeText{composed_of("あ", {}, 0)});
    tab(composing);
    expect(text_of(composing) == "print(\"tool\", main\t)" &&
               composing.controller().snippet_active(),
           "while the IME composes inside a field Tab neither walks nor expands");
    Editing mapped(settings_with(true, true));
    vim_ready(mapped, "");
    static_cast<void>(run_ex(mapped.controller(), "inoremap jk <Esc>"));
    pressed(mapped, "ilog<Tab>mainj<Tab>");
    expect(vim_body(mapped.controller().frame()) == "print(\"tool\", mainj\t)",
           "a Tab that flushes a waiting map inside a field does not expand");
}
} // namespace

void verify_user_snippet_contracts()
{
    verify_user_snippet_reading();
    verify_read_timing();
    verify_read_after_first_frame();
    verify_read_when_switched_on();
    verify_ordinary_tab();
    verify_vim_tab();
    verify_notices_and_reload();
    verify_ordinary_stops();
    verify_ordinary_details();
    verify_vim_stops();
    verify_notice_once_and_rereading();
    verify_same_first_line();
    verify_line_variables();
    verify_notice_texts();
    verify_variable_values();
    verify_vim_more_stops();
    verify_ordinary_more_stops();
    verify_stops_inside_fields();
}
} // namespace nenenib::tests
