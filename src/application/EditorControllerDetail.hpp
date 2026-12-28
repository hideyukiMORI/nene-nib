#pragma once

#include "Composition.hpp"
#include "CompositionView.hpp"
#include "DisplayLanguage.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "DocumentState.hpp"
#include "DocumentView.hpp"
#include "Edit.hpp"
#include "EditHistory.hpp"
#include "EditLines.hpp"
#include "EditMode.hpp"
#include "EditorIntent.hpp"
#include "EditorState.hpp"
#include "ExplorerRow.hpp"
#include "ExplorerTree.hpp"
#include "FileFailure.hpp"
#include "FileIdentity.hpp"
#include "FilePath.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LspTextEdit.hpp"
#include "OpenedDocument.hpp"
#include "ParkedTab.hpp"
#include "ScrollExtent.hpp"
#include "SearchLine.hpp"
#include "TextBuffer.hpp"
#include "UiMessage.hpp"
#include "UnloadedDocument.hpp"
#include "VimMarks.hpp"
#include "VimPattern.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

// EditorController の群（ADR 0158）の 2 つ以上が呼ぶ補助と定数。controller の .cpp だけが include
// する。
namespace nenenib::application::detail
{
// 合図（裏の仕事の完了と時計の合図: WorkCompleted・AutosaveTick・PreviewTick・
// LanguageServerTick・MapTimeout・TabTipTick・選ぶ欄の一覧の頭文字の 1 秒 SettingsChoiceTimeout・
// #1926）。「この意図は合図か」を決める 1
// 本で、not_user_operation と 上下の移動の狙いの横位置を保つ側（keeps_wanted_x）がこれを呼ぶ（ADR
// 0062 の追補・#1296）。 合図を足すときはここに 1 行足す。
[[nodiscard]] bool is_signal(const EditorIntent &intent) noexcept;
// 使う人の操作ではない意図（合図・窓の寸法・外観・帯の hover）。keeps_tab_walk と
// begin_intent と `map` の待ちと、全面プレビューの振り分け（ADR 0155 の改訂 17）が共用する 1 本。
[[nodiscard]] bool not_user_operation(const EditorIntent &intent) noexcept;
// 設定の面の意図（ADR 0170 の追補 2 の 8 つと、画面の工程の FocusSettingsRow・ScrollSettings・
// #1836）と選ぶ欄の一覧の意図（is_settings_choice_intent・#1926）。面を開いたまま受ける側と、
// 全面プレビューの間も通す側（passes_full_preview・#1835 の M1）が共用する 1 本。
[[nodiscard]] bool is_settings_intent(const EditorIntent &intent) noexcept;
// Vim のモードの鍵の問いの面の意図 4 つ（ADR 0210）。問いの面と下の設定の面を開いたまま受ける側と、
// 全面プレビューの間も通す側が共用する 1 本。
[[nodiscard]] bool is_vim_keys_intent(const EditorIntent &intent) noexcept;
// 選ぶ欄の一覧の意図（OpenSettingsChoice・PointSettingsChoice・ScrollSettingsChoice・
// ChooseSettingsChoice・CloseSettingsChoice・TypeSettingsChoice・#1926）。一覧を開いたまま受ける
// 側が読む。どれも使う人の操作なので keeps_tab_walk にも begin_intent の表にも書かない。
[[nodiscard]] bool is_settings_choice_intent(const EditorIntent &intent) noexcept;
// アクティブな文書が何も書いていない無題か（パス無し・本文 0 バイト・履歴 0）。F1 の本文の案内
// （guide_context の untouched_untitled・ADR 0078）と起動画面（start_screen_shown・ADR 0172 の
// 決定 1）が同じこの 1 本を読む。隠す外側の条件はそれぞれが持つ。
[[nodiscard]] bool untouched_untitled(const EditorState &state) noexcept;
[[nodiscard]] core::ScrollExtent scroll_extent_for(core::EditMode mode) noexcept;
[[nodiscard]] std::string with_document_newlines(std::string_view utf8, std::string_view newline);
// 言語サーバーの編集の newText の改行を、貼り付けと同じく文書の改行の形 ending へ揃えた列（D19・
// #1997 のレビュー R2）。整形と WorkspaceEdit（#2004）が当てる前に通る 1 本。
[[nodiscard]] std::vector<core::LspTextEdit>
edits_with_document_newlines(std::vector<core::LspTextEdit> edits, core::LineEnding ending);
// 編集で行がずれたマーク（ADR 0152 の決定 6）。lines の選択肢ごとに直し方が決まる（行の規則・
// 矩形の行ごとの列・整形の編集の列）。before は編集の前の本文。replace と undo・Ctrl-r
// （undone_marks）の 1 本（#1997 の 2 回目のレビュー P1）。
[[nodiscard]] core::VimMarks edited_marks(const core::VimMarks &marks,
                                          const core::TextBuffer &before, const core::Edit &edit,
                                          const EditLines &lines);
[[nodiscard]] const core::SearchLine *previewed_line(const EditorState &state);
// 検索の入力行の語を照合器 VimPattern の文字列にした値（`/` `?` は打ったまま・「検索: 」は
// literal_pattern で逃がした形・ADR 0174 の決定 4）。検索でない入力行（「行: 」）は値なし。
[[nodiscard]] std::optional<std::string> searched_text(const core::SearchLine &line);
// 入力中のパターン（incsearch の
// preview）。大小の旗は確定の検索と同じ設定の値（#1041）。閉じる区切りの 後ろ（足しと `;`
// の連なり・`//` の直前の検索）は確定と同じ読みで除く（#2469）。
[[nodiscard]] std::optional<core::VimPattern> typed_pattern(const core::SearchLine &line,
                                                            const EditorState &state);
[[nodiscard]] const DocumentView &parked_view(const ParkedTab &tab);
[[nodiscard]] std::vector<DocumentView> tab_views(const EditorState &state,
                                                  const DocumentView &active);
[[nodiscard]] const std::optional<core::FilePath> &
parked_path(const std::shared_ptr<const DocumentState> &tab);
[[nodiscard]] std::optional<core::FilePath>
parked_path(const std::shared_ptr<const UnloadedDocument> &tab);
// 脇のタブの実体の名前（ADR 0056 の 2026-12-18 の追補）。まだ読んでいないタブは持たない。
[[nodiscard]] const std::optional<FileIdentity> &
parked_identity(const std::shared_ptr<const DocumentState> &tab);
[[nodiscard]] std::optional<FileIdentity>
parked_identity(const std::shared_ptr<const UnloadedDocument> &tab);
// 帯の位置 position のタブのパス（無題なら無し・まだ読んでいないタブも読まずに・#1790 で
// EditorControllerTabs.cpp から公開した）。
[[nodiscard]] std::optional<core::FilePath> tab_path_at(const EditorState &state,
                                                        std::size_t position);
// 帯の位置 position のタブの、履歴に覚える経路（remembered_path_of・無題とまだ書いていない文書は
// 無し・まだ読んでいないタブは在るファイル）。
[[nodiscard]] std::optional<core::FilePath> remembered_path_at(const EditorState &state,
                                                               std::size_t position);
[[nodiscard]] core::LineNumber line_within(const core::TextBuffer &text, core::LineNumber line);
inline constexpr std::string_view clipped_mark = "…";
// 名前を 1 つ載せる 1 行。名前は prefix と suffix の残りに収まるよう末尾をコードポイントの境目で
// 落とす（題名と同じ「…」・DisplayText の 256 バイト）。named_notice と読み込み中の 1 行の共通。
[[nodiscard]] core::DisplayText named_line(std::string_view prefix, std::string name,
                                           std::string_view suffix);
// 文の表の文（置き場 {0} に名前）で作る形（#1019）。named_notice は名前の後ろに「（ほか N 件）」
// （notice_others）を付ける。
[[nodiscard]] core::DisplayText named_line(core::UiMessage message, core::DisplayLanguage language,
                                           std::string name, std::string_view suffix);
// まだ無いファイルの名前で開いた報せ `"名前" [New]`（Vim の文・訳さない・#2251）。
[[nodiscard]] core::DisplayText new_file_line(const core::FilePath &path);
[[nodiscard]] std::string_view ex_write_failure(FileFailure failure) noexcept;
// ディスクの本文が保存時点（か開いた時点）の本文と文字コードと同じか（ADR 0202 の決定 4 の
// 比べ方・定義は EditorControllerOutsideChanges.cpp）。アクティブと脇の束（#2202）が共用する。
[[nodiscard]] bool matches_saved(const OpenedDocument &disk, const core::TextBuffer &text,
                                 const core::EditHistory &history, const Document &document);
[[nodiscard]] core::DisplayText named_notice(core::UiMessage message,
                                             core::DisplayLanguage language, std::string name,
                                             std::size_t others);
// 面と `:` の補完の面の見えている行数を決める窓の寸法（ADR 0150 の決定 1）。幅か高さが 0 なら
// 寸法が届く前で、行数は上限のまま。
using CommandWindow = std::tuple<std::int32_t, std::int32_t, std::uint32_t>;
[[nodiscard]] bool measured(CommandWindow window) noexcept;
[[nodiscard]] std::optional<CompositionView>
composition_view_of(const std::optional<core::Composition> &composition);
// エクスプローラーの行 row の節の経路と、経路 path の見えている行（定義は
// EditorControllerExplorer.cpp・ #2119 の段 1
// で面の鍵の群と共用にした）。「…」の行・範囲の外・見えていない節は値なし。
[[nodiscard]] std::optional<core::FilePath>
explorer_path_at(const core::ExplorerTree &tree, std::span<const core::ExplorerRow> rows,
                 std::optional<std::size_t> row);
[[nodiscard]] std::optional<std::size_t> explorer_row_of(const core::ExplorerTree &tree,
                                                         std::span<const core::ExplorerRow> rows,
                                                         const core::FilePath &path);
} // namespace nenenib::application::detail
