// 契約 --user-snippets の application の側（#2264・ADR 0205 の決定 2・5・7〜9）。読みを頼むのは
// 補完の面を最初に開くときと F1 の「スニペットを読み直す」だけ（打鍵・Tab は頼まない）、手で開いた
// 面の候補と確定（変数の値つき）、prefix ＋ Tab（通常モードの snippettab・Vim の snippettabvim・
// 録画中は展開しない・読んだ物が無ければ今までどおりの字下げ）、壊れたファイルの知らせ、フォルダを
// 開く頼み。替え玉 ScriptedSnippets だけを使い、ファイルもシェルも触らない。
#include "ChooseCompletion.hpp"
#include "CompletionRowView.hpp"
#include "CompletionSource.hpp"
#include "CompletionView.hpp"
#include "EditMode.hpp"
#include "Editing.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "FilePath.hpp"
#include "IndentShift.hpp"
#include "InsertText.hpp"
#include "OpenCompletion.hpp"
#include "OpenDocument.hpp"
#include "OpenSnippetFolder.hpp"
#include "ReloadSnippets.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "ShiftIndent.hpp"
#include "SnippetFolderFailure.hpp"
#include "TestSupport.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"
#include "WorkCompleted.hpp"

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
    expect(message_of(editing).find('3') != std::string::npos,
           "a clean reload tells how many snippets were read");
    applied(editing.controller(), app::OpenSnippetFolder{});
    editing.snippets().serve_opened(std::unexpected(app::SnippetFolderFailure::failed));
    static_cast<void>(editing.controller().apply_frame(app::WorkCompleted{}));
    expect(editing.snippets().opens() == 1 && editing.snippets().opened_collects() == 1 &&
               !message_of(editing).empty(),
           "opening the folder is asked once and a failure is told");
}
} // namespace

void verify_user_snippet_contracts()
{
    verify_user_snippet_reading();
    verify_read_timing();
    verify_ordinary_tab();
    verify_vim_tab();
    verify_notices_and_reload();
}
} // namespace nenenib::tests
