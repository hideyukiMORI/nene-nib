#pragma once
// 契約 --completion-face のゴーストテキストの試験（GhostTextTests.cpp・GhostTextCasesTests.cpp）が
// 共に使う手順（#2137）。定義は GhostTextTests.cpp。替え玉 ScriptedLanguageServer だけを使い、窓も
// 使わない。
#include "CompletionStep.hpp"
#include "Editing.hpp"
#include "EditorFrame.hpp"
#include "MapRow.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests::ghost
{
inline constexpr std::string_view source_path = "C:\\work\\main.cpp";
inline constexpr std::string_view completion_method = "textDocument/completion";
inline constexpr std::string_view three_items =
    R"([{"label":"empty"},{"label":"size"},{"label":"swap"}])";
inline constexpr std::size_t shown_lines = 4;

// 言語サーバーがオフの設定（ghost は `features=ghosttext`）。
[[nodiscard]] SettingsReading plain_settings(bool ghost);
// cpp に替え玉のサーバーを置いた lsp=on の設定（maps は `map.` の行）。
[[nodiscard]] SettingsReading lsp_settings(bool ghost, std::vector<core::MapRow> maps = {});
// main.cpp（中身 content）を開いて補完の能力つきで `initialize` に答え、キャレットを本文の終わりへ
// 置く。vim なら Vim のモードにする。
void capable(Editing &editing, bool vim, std::string_view content = "int main() {}\n");
// 最後の補完の要求に result で答えた後の frame。
[[nodiscard]] application::EditorFrame answered(Editing &editing, std::string_view result);
// 通常モードで 1 バイトずつ打った後の frame。
application::EditorFrame typed(Editing &editing, std::string_view text);
// Vim の鍵の列（`<Esc>` などの記法）を打った後の frame。
application::EditorFrame pressed(Editing &editing, std::string_view keys);
[[nodiscard]] application::EditorFrame opened(Editing &editing);
[[nodiscard]] application::EditorFrame stepped(Editing &editing, application::CompletionStep step);
// ゴーストの字（無ければ "<none>"）。
[[nodiscard]] std::string ghost_of(const application::EditorFrame &frame);
[[nodiscard]] std::string text_of(Editing &editing);
// 性質: 通常モードで Tab（窓は completion_commits が真のとき ChooseCompletion を送る）を押すと、
// 本文の終わりにゴーストの字がそのまま増える（キャレットは本文の終わり）。押した後に undo で戻す。
[[nodiscard]] bool ordinary_tab_adds_ghost(Editing &editing, const application::EditorFrame &frame);
} // namespace nenenib::tests::ghost
