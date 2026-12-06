// 契約 --completion-face のゴーストテキストの個別の場合（Issue #2137・PR #2184 のレビュー 7・
// ADR 0200 の決定 1〜3）。CRLF の文書の改行を含む候補・`textEdit` が語の頭より後ろから始まる候補・
// 複数バイトの字・`filterText` と `insertText` が違う候補・`insertText` が空の候補・Tab の字を含む
// 候補、Vim の自動の面の直せない行、`map` の左辺の待ち・変換中・Ctrl-r の待ちで出さないこと、split
// でも操作中の枠の行だけが持つこと、録画と `.` が機能のオンとオフで同じこと、言語サーバーがオフで
// 面が閉じている打鍵が port に触れないこと。替え玉 ScriptedLanguageServer
// だけを使い、窓も使わない。
#include "ChooseCompletion.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionStep.hpp"
#include "ComposeText.hpp"
#include "EditMode.hpp"
#include "EditorFrame.hpp"
#include "GhostText.hpp"
#include "GhostTextSupport.hpp"
#include "InsertText.hpp"
#include "MapRow.hpp"
#include "OpenCompletion.hpp"
#include "PaneFrame.hpp"
#include "Scopes.hpp"
#include "SelectEditMode.hpp"
#include "SplitLayout.hpp"
#include "SplitPane.hpp"
#include "TestSupport.hpp"
#include "TextViewGeometry.hpp"
#include "VimModeSet.hpp"
#include "VimNamedRegisters.hpp"
#include "VimTestSupport.hpp"
#include "VisibleLines.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace nenenib::tests::ghost
{
namespace
{
namespace app = nenenib::application;
namespace core = nenenib::core;

constexpr core::VimModeSet insert_modes{false, true, false, false, false};
// 2 行目の文字 3（語の頭 `x.` の後ろの 1 字の後）から置き換える候補（`s` を打った後に届く）。
constexpr std::string_view after_origin_item =
    R"([{"label":"size","textEdit":{"range":{"start":{"line":1,"character":3},"end":{"line":1,"character":3}},"newText":"ize"}}])";
// Vim の engine の語に直せない候補（終わりが要求のときのキャレットでない）が先頭、直せる候補が 2
// 行目。
constexpr std::string_view unwritable_first =
    R"([{"label":"far","textEdit":{"range":{"start":{"line":1,"character":3},"end":{"line":1,"character":3}},"newText":"far"}},{"label":"size"}])";

[[nodiscard]] std::string macro_of(Editing &editing, char32_t name)
{
    const core::VimState &vim = editing.controller().vim_state();
    return vim.registers.registers.at(core::vim_register_index(name).value_or(0)).value().text;
}

// CRLF の文書で改行を含む候補: ゴーストは最初の行だけ、Tab は全部の行を文書の改行で入れる。
void verify_crlf()
{
    Editing editing(lsp_settings(true));
    capable(editing, false, "int main() {}\r\n");
    static_cast<void>(typed(editing, "x."));
    const auto shown = answered(editing, R"([{"label":"pair","insertText":"pair\nnext"}])");
    expect(ghost_of(shown) == "pair" &&
               editing.controller().completion_commits(app::CompletionCommitKey::tab),
           "a CRLF document shows the first line of a candidate with a line break");
    static_cast<void>(editing.controller().apply_frame(app::ChooseCompletion{}));
    expect(editing.controller().text().text() == "int main() {}\r\nx.pair\r\nnext",
           "Tab puts every line of the candidate in with the document's CRLF");
}

// `textEdit` が語の頭より後ろから始まる候補・複数バイトの字・`filterText` と `insertText` が違う
// 候補: ゴーストの字は Tab で増える字と同じ。
void verify_ordinary_shapes()
{
    Editing after(lsp_settings(true));
    capable(after, false);
    static_cast<void>(typed(after, "x.s"));
    const auto edited = answered(after, after_origin_item);
    expect(ghost_of(edited) == "ize" && ordinary_tab_adds_ghost(after, edited),
           "a text edit that starts after the word start shows what Tab adds");

    Editing wide(plain_settings(true));
    static_cast<void>(wide.controller().apply(app::VisibleLines{shown_lines}));
    static_cast<void>(wide.controller().apply_frame(app::InsertText{"あいう あ"}));
    const auto face = opened(wide);
    expect(ghost_of(face) == "いう" && ordinary_tab_adds_ghost(wide, face),
           "a multibyte candidate shows the rest after the typed multibyte character");

    Editing filtered(lsp_settings(true));
    capable(filtered, false);
    static_cast<void>(typed(filtered, "x."));
    const auto whole =
        answered(filtered, R"j([{"label":"bar","filterText":"foo","insertText":"foo()"}])j");
    const auto narrowed = typed(filtered, "f");
    expect(ghost_of(whole) == "foo()" && ghost_of(narrowed) == "oo()" &&
               ordinary_tab_adds_ghost(filtered, narrowed),
           "the ghost follows the inserted text, not the label or the filter text");
}

// `insertText` が空の候補は出さない（Tab は何も足さない）。Tab の字を含む候補は Tab の手前まで。
void verify_empty_and_tab()
{
    Editing empty(lsp_settings(true));
    capable(empty, false);
    static_cast<void>(typed(empty, "x."));
    const auto none = answered(empty, R"([{"label":"bar","insertText":""}])");
    const bool adds = empty.controller().completion_commits(app::CompletionCommitKey::tab);
    const auto typed_b = typed(empty, "b");
    expect(none.completion.has_value() && !none.ghost.has_value() && !adds &&
               !typed_b.ghost.has_value(),
           "an empty inserted text shows no ghost");

    Editing tabbed(lsp_settings(true));
    capable(tabbed, false);
    static_cast<void>(typed(tabbed, "x."));
    const auto cut = answered(tabbed, R"([{"label":"pair","insertText":"pair\tnext"}])");
    expect(ghost_of(cut) == "pair", "the ghost stops before a Tab in the candidate");
}

// Vim の自動の面: 直せない行が先頭なら、選ばずに出すのは直せる 2 行目で、Tab もその行を入れる。
// ↓ で直せない行を選ぶと出さない（その Tab の振る舞いは #2147 の Tab の表で決める）。
void verify_vim_unwritable()
{
    Editing editing(lsp_settings(true));
    capable(editing, true);
    static_cast<void>(pressed(editing, "ox."));
    const auto shown = answered(editing, unwritable_first);
    expect(ghost_of(shown) == "size", "the ghost skips a top row that cannot be written");
    static_cast<void>(pressed(editing, "<Tab>"));
    expect(vim_body(editing.controller().frame()) == "int main() {}\nx.size\n",
           "Tab without a chosen row puts the ghost text in");

    Editing chosen(lsp_settings(true));
    capable(chosen, true);
    static_cast<void>(pressed(chosen, "ox."));
    static_cast<void>(answered(chosen, unwritable_first));
    const auto down = stepped(chosen, app::CompletionStep::next);
    expect(down.completion.has_value() && !down.ghost.has_value(),
           "no ghost when Down chooses a row that cannot be written");
}

// `map` の左辺の待ち・変換中・Ctrl-r のレジスタの待ちでは出さない。
void verify_waits()
{
    Editing mapped(lsp_settings(true, {core::MapRow{insert_modes, "jk", "<Esc>", false}}));
    capable(mapped, true);
    static_cast<void>(pressed(mapped, "ox."));
    const auto shown = answered(mapped, three_items);
    const auto waiting = pressed(mapped, "j");
    expect(ghost_of(shown) == "empty" && waiting.completion.has_value() &&
               !waiting.ghost.has_value(),
           "no ghost while a map waits for the rest of its left side");

    Editing composing(lsp_settings(true));
    capable(composing, false);
    static_cast<void>(typed(composing, "x."));
    static_cast<void>(answered(composing, three_items));
    const auto composed =
        composing.controller().apply_frame(app::ComposeText{composed_of("\xE3\x81\x82", {}, 3)});
    expect(composed.composition.has_value() && !composed.ghost.has_value(),
           "no ghost while the IME is composing");

    Editing register_wait(lsp_settings(true));
    capable(register_wait, true);
    static_cast<void>(pressed(register_wait, "ox."));
    static_cast<void>(answered(register_wait, three_items));
    const auto named = pressed(register_wait, "<C-r>");
    expect(!named.ghost.has_value() && !register_wait.controller().completion_open(),
           "Ctrl-r closes the automatic face, so its register wait shows no ghost");
}

// split: ゴーストは操作中の枠の行（frame の lines）の値で、もう 1
// つの枠（受け身）の表示値は持たない （renderer は操作中の枠にだけ描く）。
void verify_split()
{
    Editing editing(plain_settings(true));
    static_cast<void>(editing.controller().apply(
        app::VisibleLines{shown_lines, core::TextViewGeometry{400, 20, 96}}));
    static_cast<void>(typed(editing, "alpha al"));
    static_cast<void>(
        editing.controller().apply_frame(app::SplitPane{core::SplitLayout::vertical}));
    const auto face = opened(editing);
    const auto *other =
        face.other.has_value() ? std::get_if<app::PaneFrame>(&face.other.value()) : nullptr;
    expect(other != nullptr && ghost_of(face) == "pha" &&
               face.ghost.value_or(app::GhostText{}).line == face.caret.position.line,
           "with a split the ghost belongs to the active pane's caret line only");
}

// 録画して `.` と `@a` を流した結果（マクロの中身・録画の後・`.` の後・`@a` の後の本文を `|`
// でつないだ字）。
[[nodiscard]] std::string recorded_run(bool ghost)
{
    Editing editing(lsp_settings(ghost));
    capable(editing, true);
    static_cast<void>(pressed(editing, "qaox."));
    static_cast<void>(answered(editing, three_items));
    static_cast<void>(pressed(editing, "s<Tab> y."));
    static_cast<void>(answered(editing, three_items));
    static_cast<void>(stepped(editing, app::CompletionStep::next));
    static_cast<void>(stepped(editing, app::CompletionStep::next));
    static_cast<void>(pressed(editing, "<Tab><Esc>q"));
    std::string run = macro_of(editing, U'a') + "|" + vim_body(editing.controller().frame());
    static_cast<void>(pressed(editing, "."));
    run += "|" + vim_body(editing.controller().frame());
    static_cast<void>(pressed(editing, "@a"));
    return run + "|" + vim_body(editing.controller().frame());
}

// 録画と `.`: 機能がオンでもオフでも、録った中身と `.` と再生の結果が同じ。
void verify_recording()
{
    const std::string on = recorded_run(true);
    const std::string off = recorded_run(false);
    expect(on == off && on.starts_with("ox.size y.size\x1b|"),
           "recording, dot and replay are the same with the ghost on and off");
}

// 言語サーバーがオフで面が閉じている打鍵（通常モードと Vim の INSERT）は言語サーバーの port に
// 触れず、ゴーストも出さない（ADR 0200 の段 1 の受け入れの筋）。
void verify_quiet_typing()
{
    Editing editing(plain_settings(true));
    static_cast<void>(editing.controller().apply(app::VisibleLines{shown_lines}));
    const auto ordinary = typed(editing, "alpha be");
    applied(editing.controller(), app::SelectEditMode{core::EditMode::vim});
    const auto vim = pressed(editing, "oal");
    expect(!ordinary.completion.has_value() && !ordinary.ghost.has_value() &&
               !vim.completion.has_value() && !vim.ghost.has_value() &&
               editing.language_server().touches() == 0 &&
               editing.language_server_search().touches() == 0,
           "typing with the server off and the face closed touches no language server port");
}
} // namespace
} // namespace nenenib::tests::ghost

namespace nenenib::tests
{
void verify_ghost_text_cases()
{
    ghost::verify_crlf();
    ghost::verify_ordinary_shapes();
    ghost::verify_empty_and_tab();
    ghost::verify_vim_unwritable();
    ghost::verify_waits();
    ghost::verify_split();
    ghost::verify_recording();
    ghost::verify_quiet_typing();
}
} // namespace nenenib::tests
