#pragma once

#include "Appearance.hpp"
#include "AutosaveId.hpp"
#include "CommandInput.hpp"
#include "Composition.hpp"
#include "DiagnosticsOrigin.hpp"
#include "DiskState.hpp"
#include "DisplayForm.hpp"
#include "DisplayInquiry.hpp"
#include "DisplayInquiryCause.hpp"
#include "DisplayLanguage.hpp"
#include "Document.hpp"
#include "DocumentReading.hpp"
#include "DocumentState.hpp"
#include "Edit.hpp"
#include "EditHistory.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "ExplorerState.hpp"
#include "FileFailure.hpp"
#include "FileStamp.hpp"
#include "FindState.hpp"
#include "InputHistory.hpp"
#include "Language.hpp"
#include "LanguageAnswers.hpp"
#include "LineEnding.hpp"
#include "LinkCardView.hpp"
#include "OutsideQuestion.hpp"
#include "ParkedTab.hpp"
#include "PreviewPlacement.hpp"
#include "PreviewTableGrip.hpp"
#include "PreviewTableScrolls.hpp"
#include "PreviewView.hpp"
#include "ScrollState.hpp"
#include "SearchPreview.hpp"
#include "Selection.hpp"
#include "SettingsIssue.hpp"
#include "SharedDiagnostics.hpp"
#include "SplitLayout.hpp"
#include "SplitShare.hpp"
#include "SplitState.hpp"
#include "TabRecency.hpp"
#include "TabSweep.hpp"
#include "TabTipPhase.hpp"
#include "TextBuffer.hpp"
#include "TitleBarTarget.hpp"
#include "UnloadedDocument.hpp"
#include "VimEmptyText.hpp"
#include "VimEndOfLine.hpp"
#include "VimIndent.hpp"
#include "VimKey.hpp"
#include "VimMarks.hpp"
#include "VimState.hpp"
#include "VimWhichWrap.hpp"
#include "WindowQuit.hpp"
#include "WordTable.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace nenenib::application
{
// 本文・選択・履歴・スクロール・改行・外観・編集モード・Vim の状態・文書の唯一の所有者
// （ARC-004）。Vim の状態は値型で、次の状態を決めるのは core の純関数（ADR 0012 の決定 1）。
// 公開値は不変で、次状態を返す（ARC-005 / CPP-003）。生成経路は create ただ 1 つ（CPP-007）。
class EditorState final
{
  public:
    [[nodiscard]] static EditorState create(core::Appearance appearance, core::EditMode mode);

    [[nodiscard]] const core::TextBuffer &text() const noexcept;
    // Vim のモードが見る本文（ADR 0188 の決定 2・4）。Vim のモードで eol の旗が立ち、本文が改行で
    // 終わる間は最後の改行を除いた本文で、ほかは text() と同じ。engine に渡す本文と画面の行の数・
    // 位置の解決（VisualTextView）はこれを読み、編集・保存は text() を読む。除いた本文は本文か旗が
    // 変わったときだけ作り直す（決定 7）。位置は text() と同じ（除いた後ろの改行だけが無い）。
    [[nodiscard]] const core::TextBuffer &vim_text() const noexcept;
    // vim_text() が空のときの読み方（決定 3 (c)）。eol の文書 `\n` を除いた空なら one_line。
    [[nodiscard]] core::VimEmptyText vim_empty_text() const noexcept;
    // 旗が立っているか（決定 1）。立っている文書は、Vim のモードの編集で空の本文が空でなくなった
    // ときに最後の改行を足し直す（決定 3 (a)・controller の replace）。
    [[nodiscard]] bool vim_eol() const noexcept;
    [[nodiscard]] const core::Selection &selection() const noexcept;
    [[nodiscard]] const core::EditHistory &history() const noexcept;
    [[nodiscard]] const ScrollState &scroll() const noexcept;
    [[nodiscard]] core::CaretAffinity caret_affinity() const noexcept;
    [[nodiscard]] EditorState with_caret_affinity(core::CaretAffinity affinity) const &;
    [[nodiscard]] EditorState with_caret_affinity(core::CaretAffinity affinity) &&;
    // 改行の形は本文が持つ。状態は写しを持たない（判別の経路を 1 本にする・ADR 0036 の決定 1）。
    [[nodiscard]] core::LineEnding line_ending() const noexcept;
    [[nodiscard]] core::Appearance appearance() const noexcept;
    [[nodiscard]] core::EditMode mode() const noexcept;
    [[nodiscard]] const core::VimState &vim() const noexcept;
    [[nodiscard]] const Document &document() const noexcept;
    // 変換中の文字列は本文の外にある（ADR 0014 の決定 2）。変換していない間は空。
    [[nodiscard]] const std::optional<core::Composition> &composition() const noexcept;
    [[nodiscard]] std::optional<FileFailure> last_failure() const noexcept;
    // 参照は次の with_settings まで。設定を変えた後は読み直す（#2307）。
    [[nodiscard]] const core::EditorSettings &settings() const noexcept;
    [[nodiscard]] const core::ThemeCatalog &themes() const noexcept;
    [[nodiscard]] EditorState with_themes(core::ThemeCatalog themes) const;
    [[nodiscard]] std::optional<SettingsIssue> settings_failure() const noexcept;
    [[nodiscard]] const std::optional<CommandInput> &command_input() const noexcept;
    [[nodiscard]] const std::optional<core::DisplayText> &command_message() const noexcept;
    // `:` と検索の入力行の履歴（#725・ADR 0022 決定 2 の追補）。窓に 1 つずつで、タブの切り替え
    // では変わらない。足すのは controller の確定（submit）だけ。
    [[nodiscard]] const core::InputHistory &ex_history() const noexcept;
    [[nodiscard]] const core::InputHistory &search_history() const noexcept;
    [[nodiscard]] EditorState with_ex_history(core::InputHistory history) const;
    [[nodiscard]] EditorState with_search_history(core::InputHistory history) const;
    // エクスプローラー（ADR 0162 の決定 3）。窓に 1 つで、タブの切り替え・閉じる・開くでは
    // 変わらない。置くのは controller の explorer の群（EditorControllerExplorer.cpp）と、
    // Ctrl+P の面を開くときに焦点を本文へ戻す 1 か所だけ。
    [[nodiscard]] const ExplorerState &explorer() const noexcept;
    [[nodiscard]] EditorState with_explorer(ExplorerState explorer) const;
    // 通常モードの検索（ADR 0174 の決定 3）。窓に 1 つで保存せず、タブの切り替えでは変わらない。
    // 置くのは controller の「検索: 」の確定だけ。
    [[nodiscard]] const FindState &find() const noexcept;
    [[nodiscard]] EditorState with_find(FindState find) const;
    // Vim の `map` の左辺の途中で積んだ鍵（ADR 0176 の決定 3・4）。窓に 1 つで、engine にはまだ
    // 渡していない。積むのと流して空にするのは controller の打った鍵の入口と MapTimeout と
    // 「先に流す」意図の入口だけ。表が空なら常に空。
    [[nodiscard]] const std::vector<core::VimKey> &key_map_pending() const noexcept;
    [[nodiscard]] EditorState with_key_map_pending(std::vector<core::VimKey> pending) const;
    // 検索の入力行が開いているあいだだけ値を持つ（ADR 0041 の決定 2）。
    [[nodiscard]] const std::optional<SearchPreview> &search_preview() const noexcept;
    // VISUAL・行単位・矩形から開いた `:` の入力行が開いているあいだだけ真（ADR 0022 の追補
    // #1526 の段 #1572）。立てるのは入力行を開く効果の 1 か所で、倒れるのは with_command_input が
    // 入力行を閉じるか Ex でない面に置き換えたとき。frame はこの間、前の選択を選択の区間に載せる。
    [[nodiscard]] bool visual_command_line() const noexcept;
    // 今の入力行が Ex の行のときだけ立つ（ほかの面のときは倒れたまま）。
    [[nodiscard]] EditorState with_visual_command_line(bool from_visual) const;
    // Vim の `:` `/` `?` の行で `Ctrl-R` を打ち、次の鍵（レジスタの名前）を待っている間だけ真
    // （c_CTRL-R・#2192）。立てるのは controller の `Ctrl-R` の 1
    // か所、倒すのは次の鍵を受けた所と、 with_command_input
    // が入力行を閉じるか別の種類の入力行に置き換えたとき。
    [[nodiscard]] bool command_register_wait() const noexcept;
    [[nodiscard]] EditorState with_command_register_wait(bool waiting) const;

    [[nodiscard]] EditorState with_appearance(core::Appearance appearance) const;
    [[nodiscard]] EditorState with_mode(core::EditMode mode) const;
    // 解決済みの表示言語（ADR 0123 の追補 2026-11-13 の決定 3・#1019）。窓に 1 つで、タブの切り替え
    // では変わらない。既定は japanese（いままでの表示）。置くのは合成ルートの起動の解決と
    // `:set language=` だけ（どちらも T1b）。
    [[nodiscard]] core::DisplayLanguage display_language() const noexcept;
    [[nodiscard]] EditorState with_display_language(core::DisplayLanguage language) const;
    // アクティブな文書に効く字下げの値（#2088・ADR 0196）。設定の既定（EditorSettings.indent・
    // with_settings が写す）に文書の上書き（Document::indent_override・with_indent_override
    // が置く）を 重ねた core::indent_for の答え（#2463）。text().tab_stop() はいつもこの値の
    // tab_stop と同じ （fit_tab_stop の 1 か所が保つ）。読むのは engine の view
    // を作る所・整形の値・F1 の字下げの作り直し（retab_shift_columns）。
    [[nodiscard]] core::VimIndent vim_indent() const noexcept;
    [[nodiscard]] EditorState with_indent_override(core::IndentOverride local) const;
    // 'whichwrap' の Vim の文字列（#2213）。正本は設定（EditorSettings.whichwrap）。engine の view
    // には設定を写したときに 1 回だけ解いた旗の組（vim_which_wrap_flags）を渡し、打鍵のたびに文字列
    // を読み直さない（レビュー n1）。
    [[nodiscard]] const std::string &vim_whichwrap() const noexcept;
    [[nodiscard]] core::VimWhichWrap vim_which_wrap_flags() const noexcept;
    // lvalue は元を保ち、所有権を渡した一時値は同じ更新経路で消費する（ADR 0081）。
    [[nodiscard]] EditorState with_vim(core::VimState vim) const &;
    [[nodiscard]] EditorState with_vim(core::VimState vim) &&;
    [[nodiscard]] EditorState with_selection(core::Selection selection) const &;
    [[nodiscard]] EditorState with_selection(core::Selection selection) &&;
    [[nodiscard]] EditorState with_scroll(ScrollState scroll) const &;
    [[nodiscard]] EditorState with_scroll(ScrollState scroll) &&;
    // 本文・選択・履歴・文書の保存位置を 1 つの編集で一緒に反映する。
    [[nodiscard]] EditorState with_edit(core::TextBuffer text, core::Selection selection,
                                        core::EditHistory history, Document document) const &;
    [[nodiscard]] EditorState with_edit(core::TextBuffer text, core::Selection selection,
                                        core::EditHistory history, Document document) &&;
    // 語の表（ADR 0169 の決定 1）を、今の本文に edit を当てた後の表にする。本文はまだ変えない
    // （続けて with_edit を呼ぶ）。本文を編集で変える 3 か所（controller の replace・undo・redo）が
    // with_edit の直前に呼ぶ。表を作っていない文書は何も変えない（費用 0）。消える＋入るが
    // core::word_table_edit_limit を超える編集と、上限を超える本文では表を捨てる。
    [[nodiscard]] EditorState with_words_edited(const core::Edit &edit) const &;
    [[nodiscard]] EditorState with_words_edited(const core::Edit &edit) &&;
    // 語の表が無ければ今の本文から作る（1 MiB 超は作らない）。作るのは最初に補完を使ったときの
    // 1 か所（controller の insert_completion）だけで、開く・切り替える・戻す道は作らない。
    [[nodiscard]] EditorState with_word_table() const;
    // アクティブな文書の語の表（作っていなければ空）。
    [[nodiscard]] const std::optional<core::WordTable> &word_table() const noexcept;
    // 読み込み済みの他のタブの語の表（帯の順・ADR 0169 の決定 1）。まだ読んでいない文書と表を
    // 作っていない文書は含めない。指す先は次に状態を写すまで。
    [[nodiscard]] std::vector<const core::WordTable *> parked_word_tables() const;
    [[nodiscard]] EditorState with_history(core::EditHistory history) const &;
    [[nodiscard]] EditorState with_history(core::EditHistory history) &&;
    [[nodiscard]] EditorState with_document(Document document) const &;
    [[nodiscard]] EditorState with_document(Document document) &&;
    // 1 意図だけの失敗・終了・閉じる要求・操作要求を 1 回の写しで戻す。
    [[nodiscard]] EditorState with_intent_cleared() const;
    [[nodiscard]] EditorState with_composition(std::optional<core::Composition> composition) const;
    [[nodiscard]] EditorState with_failure(std::optional<FileFailure> failure) const;
    [[nodiscard]] EditorState with_settings(core::EditorSettings settings) const;
    [[nodiscard]] EditorState with_settings_failure(std::optional<SettingsIssue> failure) const;
    [[nodiscard]] EditorState with_command_input(std::optional<CommandInput> command) const;
    [[nodiscard]] EditorState with_command_message(std::optional<core::DisplayText> message) const;
    // 裏で読んでいる最中の要求（ADR 0159 の決定 4・5・追補 1・4）。頼んだ順に並び、開く要求は
    // この順に採る。まだ読んでいないタブの読みは行き先のタブを退避番号で名指す。置くのと消すのは
    // controller の開く道・reach_tab・揃った結果の採用・取消だけ。
    [[nodiscard]] const std::vector<DocumentReading> &readings() const noexcept;
    [[nodiscard]] EditorState with_readings(std::vector<DocumentReading> readings) const;
    [[nodiscard]] EditorState with_search_preview(std::optional<SearchPreview> preview) const;
    // 開いた本文で入れ替える。履歴は空・キャレットとスクロールは先頭に戻り、
    // モードと外観は保たれる（ADR 0010 の決定 8）。
    [[nodiscard]] EditorState with_opened(core::TextBuffer text, Document document) const;
    // 表示形式（ADR 0140 の決定 2・3）。アクティブな文書のもので、開いた文書・新しいタブは text。
    [[nodiscard]] core::DisplayForm display() const noexcept;
    [[nodiscard]] EditorState with_display(core::DisplayForm display) const;
    // 文書の言語（ADR 0154 の決定 1・5）。アクティブな文書のもの。開いた文書はパスから引き、
    // with_document でパスが変わったときも引き直す（`:set filetype=` の上書きは捨てる）。
    // with_language は `:set filetype=` の 1 か所（controller の accept(SelectLanguage)）。
    [[nodiscard]] core::Language language() const noexcept;
    [[nodiscard]] EditorState with_language(core::Language language) const;
    // 構文の色の入れ切り（ADR 0156 の追補・#829）。アクティブな文書のもので、開いた文書・新しい
    // タブは true。with_syntax_enabled は `:syntax on|off` の 1 か所（controller の
    // accept(SelectSyntax)）。
    [[nodiscard]] bool syntax_enabled() const noexcept;
    [[nodiscard]] EditorState with_syntax_enabled(bool enabled) const;
    // 開いたときの問いの段階（決定 2）。アクティブな文書のもの。進めるのは controller の
    // ask_display と rejudge_display と accept(SelectDisplay) の 3 か所。
    [[nodiscard]] DisplayInquiry display_inquiry() const noexcept;
    // 答えを待つ問いが何から立ったか（ADR 0202 の追補 8・#2554）。待っていない段階へ進める
    // with_display_inquiry が opening に戻すので、答えた後・要らなくなった後には残らない。
    [[nodiscard]] DisplayInquiryCause display_inquiry_cause() const noexcept;
    // Vim のマーク（ADR 0152 の決定 2）。アクティブな文書のもので、置くのは controller の step_vim
    // （engine の値）と編集の 3 か所（replace・undo・redo）だけ。開いた文書は空。
    [[nodiscard]] const core::VimMarks &vim_marks() const noexcept;
    [[nodiscard]] EditorState with_vim_marks(core::VimMarks marks) const &;
    [[nodiscard]] EditorState with_vim_marks(core::VimMarks marks) &&;
    // 言語サーバーの診断（ADR 0161 の決定 2）。アクティブな文書のもので、開いた文書・新しいタブは
    // 空。置くのは controller の診断の受け（届いたとき）と編集の 1 本（ずらす）と、`didClose` の
    // 後の片付けだけ。with_parked_diagnostics は帯の位置 position の読み込み済みの脇の束に置く
    // （アクティブ・範囲の外・まだ読んでいない文書なら何も変えない）。列は不変の値を指す参照で
    // 持つので、ほかの with_* の写しは文を写さない（#1939 のレビュー R3）。
    [[nodiscard]] std::span<const core::Diagnostic> diagnostics() const noexcept;
    [[nodiscard]] std::uint64_t diagnostics_version() const noexcept;
    [[nodiscard]] core::DiagnosticsCount diagnostics_count() const noexcept;
    // 診断の出どころ（#2443）。with_diagnostics が列と一緒に置く。with_parked_diagnostics は言語
    // サーバーの診断だけを置き、`.nibrc` の診断を持つ束には置かない（出どころを混ぜない）。
    [[nodiscard]] DiagnosticsOrigin diagnostics_origin() const noexcept;
    [[nodiscard]] EditorState with_diagnostics(std::vector<core::Diagnostic> diagnostics,
                                               std::uint64_t version, core::DiagnosticsCount count,
                                               DiagnosticsOrigin origin) const;
    [[nodiscard]] EditorState with_parked_diagnostics(std::size_t position,
                                                      std::vector<core::Diagnostic> diagnostics,
                                                      std::uint64_t version,
                                                      core::DiagnosticsCount count) const;
    // 帯の位置 position の読み込み済みの脇の束の文書に、外の変更の印と様子を置く（ADR 0202 の決定
    // 3・ 4・段
    // 2。窓が前面に戻った後の確かめの答え）。アクティブ・範囲の外・まだ読んでいない文書なら
    // 何も変えない（アクティブは with_document で置く）。
    [[nodiscard]] EditorState with_parked_disk(std::size_t position, std::optional<FileStamp> stamp,
                                               DiskState disk) const;
    // 帯の位置 position の読み込み済みの脇の束を、切り替えずに保存済みにする（#2202・ADR 0056 の
    // 2026-12-08 の追補の決定 1）。束の文書を saved（保存時点・文字コード・改行の形・印を置き直した
    // 値）に替え、表示値を置くときと同じ式で作り直す。本文・選択・履歴・スクロール・マーク・診断・
    // アクティブ・使った順・帯の送り・退避番号・切り替えの回数は変えない。アクティブ・範囲の外・
    // まだ読んでいない文書なら何も変えない（アクティブは保存の道の with_document）。
    [[nodiscard]] EditorState with_parked_saved(std::size_t position, Document saved) const;
    [[nodiscard]] EditorState with_display_inquiry(DisplayInquiry inquiry) const;
    // 置くのは controller の rejudge_display の 1 か所（問いが立った直後）。
    [[nodiscard]] EditorState with_display_inquiry_cause(DisplayInquiryCause cause) const;
    // 本文を仮想桁の索引を持つ写しに置き換える（ADR 0140 の決定 4）。本文の中身・履歴・選択は
    // 変えない。持たせるのは巨大な行の文書を開いたときと、格子にするときだけ。
    [[nodiscard]] EditorState with_virtual_columns() const;
    // 格子表示を聞く印（決定 2）。close_request と同じく 1 意図だけ立ち、with_intent_cleared
    // が消す。
    [[nodiscard]] bool display_question() const noexcept;
    [[nodiscard]] EditorState with_display_question(bool question) const;
    // 保存の前の確かめが立てた問い（ADR 0202 の決定 6）。display_question と同じく 1 意図だけ立ち、
    // with_intent_cleared が消す。
    [[nodiscard]] const std::optional<OutsideQuestion> &outside_question() const noexcept;
    // 消すのは with_intent_cleared と、同じ意図の中で保存が通ったとき（値なし・#2166 のレビュー
    // m1）。
    [[nodiscard]] EditorState with_outside_question(std::optional<OutsideQuestion> question) const;
    // 読み直した本文から eol の旗を決め直す（ADR 0188 の決定 1 の口・ADR 0202 の 2026-12-07 の
    // 追補 2）。undo に載せない値で、改行の形の置き直しと同じく読み直しの道だけが使う。
    [[nodiscard]] EditorState with_vim_end_of_line_redecided() const;

    // タブ（ADR 0056 の決定 1・2）。上の欄と関数はどれも「アクティブな文書」のもので、ほかの
    // タブは不変の束として脇に置く。タブの本数は脇の束の数 + 1。
    [[nodiscard]] std::size_t tab_count() const noexcept;
    // 帯の上のアクティブの位置（0 始まり）。
    [[nodiscard]] std::size_t active_tab() const noexcept;
    // 脇に置いたタブ（帯の順・アクティブを除く）。読み込み済みの束か、まだ読んでいない文書か
    // （ADR 0059 の決定 4）。frame が表示値を並べ、契約が「切り替えても動いていないタブの束は同じ
    // 参照のまま」を見るための読み取りの口。
    [[nodiscard]] const std::vector<ParkedTab> &parked() const noexcept;
    // 帯の順の各タブの退避番号（ADR 0137 の決定 3）。タブを足す所（起動・NewTab・前回のタブの
    // 復元・自動退避から戻した文書）が通し番号を振り、閉じる・外すが列から抜く。切り替えは帯の順を変えないので触らない。
    // 番号は閉じても再利用しない。
    [[nodiscard]] const std::vector<AutosaveId> &autosave_ids() const noexcept;
    // アクティブの文書を置いてほかの束を広げた回数（切り替えの 1 か所 switched_to が 1 つ進める・
    // ADR 0137 の追補 #1625 の決定 5）。最後の砦が「意図の途中でアクティブ以外のタブに触れたか」を
    // 見分けるのに読むだけで、比較にも一覧（session）にも入れない。
    [[nodiscard]] std::uint64_t tab_switches() const noexcept;
    // 帯の位置 position がまだ読んでいない文書なら、その値。アクティブ・範囲の外・読み込み済みは
    // 値なし。読むのは controller の reach_tab だけ（ADR 0059 の決定 5）。
    [[nodiscard]] std::optional<UnloadedDocument> unloaded_at(std::size_t position) const;
    // 帯の位置 position の読み込み済みの脇の束（帯の位置 → 脇の列の写しはこの型の 1 か所）。
    // アクティブ・範囲の外・まだ読んでいない文書は nullptr。言語サーバーの didChange が意図の途中で
    // 切り替えた文書の本文と版を読む（ADR 0161 の決定 1）。
    [[nodiscard]] const DocumentState *parked_bundle_at(std::size_t position) const;
    // 前回のタブ（ADR 0059 の決定 6）。今の帯の右へ、まだ読んでいない文書を順に並べる。使った順の
    // 列にも足し、アクティブは先頭のまま。アクティブは動かさない。
    [[nodiscard]] EditorState with_restored(std::vector<UnloadedDocument> documents) const;
    // 自動退避から戻した文書（ADR 0137 の決定 6）。今の帯の末尾へ、読み込み済みの束を順に並べる。
    // 使った順の列にも足し、アクティブは先頭のまま。アクティブは動かさない。
    [[nodiscard]] EditorState with_appended(std::vector<DocumentState> documents) const;
    // 帯の位置 position のまだ読んでいない文書を、読み込み済みの束に置き換える（決定 5）。
    // アクティブ・範囲の外・読み込み済みなら何も変えない。
    [[nodiscard]] EditorState with_loaded(std::size_t position, DocumentState bundle) const;
    // 帯の位置 position のまだ読んでいない文書を、帯と使った順から外す（決定 5・D26・D27）。
    // アクティブ・範囲の外・読み込み済みなら何も変えない。
    [[nodiscard]] EditorState with_dropped(std::size_t position) const;
    // 使った順を順位から作り直す（決定 6）。ranks は帯の位置ごとの順位（0 がいちばん最近）で、
    // 本数が帯と違えば何も変えない。同じ順位は帯の順。
    [[nodiscard]] EditorState with_recency_ranked(std::span<const std::size_t> ranks) const;
    // 帯の位置 position のタブをアクティブにする。今の文書は束にして元の位置に置く（選択は
    // キャレットへ畳み、undo
    // の単位は閉じる）。範囲の外とまだ読んでいない文書なら何も変えず、アクティブ自身なら文書は
    // 動かさない（歩きの確定だけ・下の使った順）。
    [[nodiscard]] EditorState with_switched(std::size_t position) const;
    // 空の「無題」をアクティブの右に足してアクティブにする。今の文書は束にして置く。
    [[nodiscard]] EditorState with_new_tab() const;
    // 帯の位置 position のタブを捨てる。アクティブを捨てたら右隣（無ければ左隣）をアクティブに
    // する（決定 6）。範囲の外と最後の 1 つなら何も変えない（最後の 1 つは closing が受ける）。
    // アクティブを捨てて隣がまだ読んでいない文書のときも何も変えない（読むのは controller・
    // ADR 0059 の決定 5）。
    [[nodiscard]] EditorState with_closed(std::size_t position) const;
    // アクティブのタブを帯の位置 position へ動かす（`:tabmove`・#2191）。脇の束は帯の位置から
    // アクティブを抜いた順なので動かない。退避番号の列（帯の順）はアクティブの番号を抜いて position
    // へ差し、使った順は今のタブを先頭に確定してから「閉じて足す」と同じ位置の付け替えをする（順は
    // 変わらない）。範囲の外と今の位置なら何も変えない。帯の上のマウスは外す（位置がずれる）。
    [[nodiscard]] EditorState with_tab_moved(std::size_t position) const;
    // エクスプローラーで名前を変えた項目 from が to になった（#1014・ADR 0204 の決定 6）。パスが
    // from そのものか from の下（core::folder_contains
    // の畳み方）のタブ（アクティブ・脇の束・まだ読んで いない文書）のパスを to
    // の下へ付け替え、題名と言語をパスから引き直す。本文・undo・未保存の
    // 印・帯の順は変えない。当たるタブが無ければ同じ状態。
    [[nodiscard]] EditorState with_paths_moved(const core::FilePath &from,
                                               const core::FilePath &to) const;
    // ごみ箱へ送った項目 gone の下に残したタブ（アクティブと読み込み済みの脇の束）の文書を
    // DiskState::missing にする（#1014・ADR 0204 の決定
    // 6・保存のときに聞く）。まだ読んでいない文書は 印を持たない（読むときに外れる）。
    [[nodiscard]] EditorState with_paths_missing(const core::FilePath &gone) const;
    // タブの使った順（ADR 0058 の決定 2）。上の 3 つ（切り替え・足す・閉じる）が列を直し、
    // 歩きを終える。with_switched はアクティブ自身を指されても歩きを終える（着いた所の確定）。
    [[nodiscard]] const core::TabRecency &recency() const noexcept;
    // Ctrl+Tab で歩いている間だけ真（決定 3）。
    [[nodiscard]] bool tab_walking() const noexcept;
    // 歩きの 1 歩。帯の位置 position のタブへ切り替えるが、使った順の列は入れ替えない。
    // 範囲の外とまだ読んでいない文書なら何も変えない。アクティブ自身なら歩いている印だけを立てる。
    [[nodiscard]] EditorState with_walked(std::size_t position) const;
    // 歩いていれば今のタブを使った順の先頭へ動かして歩きを終える。歩いていなければ同じ状態。
    [[nodiscard]] EditorState with_walk_settled() const;
    // プレビューのタブの印（ADR 0179 の決定 1）。帯のタブの退避番号（autosave_ids と同じ通し
    // 番号）で、窓に 1 つ。付けるのは controller の開く道（with_active_transient・
    // with_transient_replaced）だけで、消すのは固定のきっかけ（without_transient・
    // controller の意図の出口）と、そのタブを閉じる with_closed。
    [[nodiscard]] const std::optional<AutosaveId> &transient() const noexcept;
    // 印のタブの帯の位置。印が無ければ値なし。
    [[nodiscard]] std::optional<std::size_t> transient_tab() const;
    // アクティブなタブに印を付ける（決定 3-3）。前の印は消える（窓に 1 つ）。
    [[nodiscard]] EditorState with_active_transient() const;
    // 印を消す（決定 4）。文書は変えない。印が無ければ同じ状態。
    [[nodiscard]] EditorState without_transient() const;
    // 印のタブの文書が保存済みか（決定 4-1・不変条件 2）。判定は save_state_of の 1 か所。印が
    // 無ければ偽。
    [[nodiscard]] bool transient_saved() const;
    // 置き換え（決定 3-2・9）。「印のタブへ切り替える → その右に新しいタブを足して text と
    // document で開く → 印のタブを閉じる」の合成で、新しい文書は印のタブの帯の位置に来てアクティブ
    // になり、新しい通し番号を持ち、印はその番号へ移る。印が無い・印の文書が保存済みでない（守りの
    // 二重化）なら置き換えず、アクティブの右に新しいタブを足して開き、そのタブに印を付ける。
    [[nodiscard]] EditorState with_transient_replaced(core::TextBuffer text,
                                                      Document document) const;
    // 最後の 1 つのタブを閉じる意図の 1 回だけ立つ（D22）。last_failure と同じく次の意図で消す。
    [[nodiscard]] bool closing() const noexcept;
    [[nodiscard]] EditorState with_closing(bool closing) const;
    // Ex の `:tabclose` が閉じたいタブの位置（ADR 0057 の決定 6）。closing と同じく
    // 1 意図だけ立ち、状態は変えない（閉じるのは ui が × と同じ閉じる流れで行う）。
    [[nodiscard]] const std::optional<std::size_t> &close_request() const noexcept;
    [[nodiscard]] EditorState with_close_request(std::optional<std::size_t> position) const;
    // 操作の一覧で選ばれた操作（ADR 0078 の決定 8）。close_request と同じく 1 意図だけ立ち、
    // 状態は変えない（実行するのは ui の run_operation）。
    [[nodiscard]] const std::optional<core::EditorOperation> &operation_request() const noexcept;
    [[nodiscard]] EditorState
    with_operation_request(std::optional<core::EditorOperation> operation) const;
    // タブのメニューの「ほかのタブを閉じる」「右のタブを閉じる」の頼み（ADR 0078 の追補 #1790）。
    // close_request と同じく 1 意図だけ立ち、状態は変えない（閉じるのは ui が × と同じ閉じる流れで
    // 1 つずつ行う）。
    [[nodiscard]] const std::optional<TabSweep> &tab_sweep_request() const noexcept;
    [[nodiscard]] EditorState with_tab_sweep_request(std::optional<TabSweep> sweep) const;
    // Ex の `:qa` の族が窓を閉じる頼み（#2202・施主決定 D160 の 1）。close_request と同じく 1 意図
    // だけ立ち、状態は変えない（閉じるのは ui が × と同じ閉じる流れで行う・タブは閉じない）。
    [[nodiscard]] const std::optional<WindowQuit> &window_quit() const noexcept;
    [[nodiscard]] EditorState with_window_quit(std::optional<WindowQuit> quit) const;
    // 帯（ADR 0056 の決定 2）。帯の幅は ui が知らせる DIP で、まだ知らないあいだは 0。送り量は
    // DIP。マウスを載せている要素は、載せていなければ nullopt。
    [[nodiscard]] std::int32_t title_bar_width() const noexcept;
    [[nodiscard]] std::int32_t tab_scroll() const noexcept;
    [[nodiscard]] const std::optional<core::TitleBarTarget> &hovered() const noexcept;
    [[nodiscard]] EditorState with_title_bar_width(std::int32_t dip) const;
    [[nodiscard]] EditorState with_tab_scroll(std::int32_t dip) const;
    [[nodiscard]] EditorState with_hovered(std::optional<core::TitleBarTarget> hovered) const;
    // タブの札の段（#1789・ADR 0056 の #1789 の追補）。どのタブかは hovered が持つ。
    [[nodiscard]] TabTipPhase tab_tip() const noexcept;
    [[nodiscard]] EditorState with_tab_tip(TabTipPhase phase) const;
    // 言語サーバーの答え（ADR 0190 の決定 1）。置くのは controller の答えの振り分けの 1 か所で、
    // 面・札・跳ぶ道（段 B / C）が読んで消す。
    [[nodiscard]] const LanguageAnswers &language_answers() const noexcept;
    [[nodiscard]] EditorState with_language_answers(LanguageAnswers answers) const;
    // 開いているリンクの札（施主決定 D106・#1869 の段 L2）。置くのは controller の
    // ClickPreviewLink、消すのは入口の close_link_card_before と札の意図。frame に載せるのは
    // 見せている結果の同じ要素に同じリンクがある間だけ（EditorController::shown_link_card）。
    [[nodiscard]] const std::optional<LinkCardView> &link_card() const noexcept;
    [[nodiscard]] EditorState with_link_card(std::optional<LinkCardView> card) const;
    // アクティブな文書のプレビューの表の横の送り（#1883・文書の値・脇に置いた束に乗る）と、窓の
    // 値のつかんだつまみ・マウスを載せた棒の表の通し番号。置くのは controller の
    // ScrollPreviewTable・HoverPreviewTable と結果の差し替え（表の数が変われば送りを捨てる）。
    [[nodiscard]] const PreviewTableScrolls &table_scrolls() const noexcept;
    [[nodiscard]] EditorState with_table_scrolls(PreviewTableScrolls scrolls) const;
    [[nodiscard]] const std::optional<PreviewTableGrip> &table_grip() const noexcept;
    [[nodiscard]] EditorState with_table_grip(std::optional<PreviewTableGrip> grip) const;
    [[nodiscard]] std::optional<std::size_t> table_hovered() const noexcept;
    [[nodiscard]] EditorState with_table_hovered(std::optional<std::size_t> table) const;

    // 枠（ADR 0148 の決定 2・3・5・9）。操作中の枠は上の欄そのもので、もう 1 つの枠は受け身の
    // 表示 PaneView として脇に 1 つだけ置く。layout == none ⇔ other が値なしで、1 枠の active_side
    // は first。
    [[nodiscard]] const SplitState &split() const noexcept;
    // 2 つの枠に分ける。もう 1 つの枠は今の文書を同じキャレット・スクロール・欲しい列で出し、
    // 操作中の枠は first の側（左か上）。none と既に 2 枠なら何も変えない。
    [[nodiscard]] EditorState with_split(core::SplitLayout layout) const;
    // もう 1 つの枠へ移る（決定 3）。同じ文書なら表示の欄（選択はキャレットに畳む・affinity・
    // スクロール・欲しい列）だけを入れ替える。違う文書なら with_switched と同じ置く・広げるの後に
    // 表示の欄を PaneView の値で置き替える。元の表示は新しいもう 1 つの枠になり、操作中の枠の側
    // （active_side）は反転する。使った順は文書が
    // 変わるときだけ直す。1 枠と、もう 1 つの枠がまだ読んでいない文書を指すとき（呼び手の誤り・
    // 読むのは controller の reach_tab）は何も変えない。
    [[nodiscard]] EditorState with_pane_swapped() const;
    // 1 枠に戻す（側は first）。文書には触れない。
    [[nodiscard]] EditorState without_split() const;
    // 操作中の枠の側（active_side）だけを反対にする（`Ctrl-w x`・#2191）。文書と表示には触れない。
    // 1 枠なら何もしない。
    [[nodiscard]] EditorState with_side_flipped() const;
    // 境界の位置を置く（ADR 0148 の 2026-11-22 の追補の決定 1）。1 枠なら何もしない。
    [[nodiscard]] EditorState with_split_share(core::SplitShare share) const;
    // 同じ文書を出しているもう 1 つの枠のキャレットと先頭行を、編集の後の本文 after の上の位置へ
    // 置く（決定 9）。写すのは controller の adjust_other_by の 1 か所で（offset_after_edit・列の道
    // は core::offset_after_pieces と offset_after_line_edit・#2243）、caret はキャレットを、
    // top_start は先頭行の行頭を写した位置。先頭行は top_start を after で行番号に戻す。違う文書を
    // 出しているとき・1 枠では何も変えない。
    [[nodiscard]] EditorState with_other_at(core::Offset caret, core::Offset top_start,
                                            const core::TextBuffer &after) const;
    // もう 1 つの枠の先頭行と画面行を置く（ScrollPane）。1 枠では何も変えない。
    [[nodiscard]] EditorState with_other_scrolled(core::LineNumber first_visible,
                                                  std::size_t first_row) const;
    // もう 1 つの枠を操作中の枠の形で読む写し（決定 8）。本文・選択（キャレットに畳む）・
    // スクロール・表示形式がもう 1 つの枠のもので、変換・入力行・検索の preview は無い。frame と
    // ScrollPane が操作中の枠と同じ関数を通すための読み取りの口で、状態には戻さない。1 枠と、
    // まだ読んでいない文書を指すときは値なし。
    [[nodiscard]] std::optional<EditorState> other_pane_state() const;
    // もう 1 つの本文の枠が見ている文書の本文（行番号の欄の桁・#1936）。other_pane_state と同じ
    // 解決（other_pane_document）を読み、状態を写さない（マウスの動くたびの道で呼ぶ）。1 枠・
    // プレビューの枠・まだ読んでいない文書は nullptr。
    [[nodiscard]] const core::TextBuffer *other_pane_text() const;
    // もう 1 つの枠が受け身の本文の枠なら、その表示（ADR 0155 の決定 1）。無い・プレビューなら
    // nullptr。指す先は次に状態を写すまで。
    [[nodiscard]] const PaneView *other_pane() const noexcept;
    // もう 1 つの枠が Markdown のプレビューなら、その値（ADR 0155 の決定 1・2）。無い・本文の枠なら
    // nullptr。指す先は次に状態を写すまで。
    [[nodiscard]] const PreviewView *preview() const noexcept;
    // もう 1 つの枠にプレビュー view を置く（決定 3）。1 枠なら左右に分け（操作中の枠は first）、
    // 本文の枠なら置き換え（枠は 2 つまで・ADR 0148 の決定 1）、プレビューなら値を差し替える。
    // 配置と側は 2 枠のまま保つ。閉じるのは without_split。
    [[nodiscard]] EditorState with_preview(PreviewView view) const;
    // 全面のプレビュー（ADR 0155 の改訂 15）。無ければ nullptr。指す先は次に状態を写すまで。
    [[nodiscard]] const PreviewView *full_preview() const noexcept;
    // 見せているプレビュー（全面ならそれ、側ならもう 1 つの枠のもの・無ければ nullptr）。券・tick・
    // 結果の採用・錨はこの 1 つを読む（決定 5〜9 は見せ方に依らない・改訂 19）。
    [[nodiscard]] const PreviewView *shown_preview() const noexcept;
    // 見せているプレビューの値を差し替える（全面なら全面、そうでなければ with_preview と同じ）。
    [[nodiscard]] EditorState with_shown_preview(PreviewView view) const;
    // 今の見せ方（全面・側・無し）。
    [[nodiscard]] PreviewPlacement preview_placement() const noexcept;
    // 全面へ（改訂 15）。側のプレビューがあればその値を移し（枠は 1 つに戻し、配置と側を覚える）、
    // 無ければ fresh を置く。もう 1 つの枠が本文の枠なら、そのまま保って隠す。既に全面なら何も
    // 変えない。戻り先（Esc）は移る前の見せ方。
    [[nodiscard]] EditorState with_full_preview(PreviewView fresh) const;
    // 全面をやめて placement（off か side）へ（改訂 16）。side なら全面の値をもう 1 つの枠へ移す
    // （1 枠なら覚えた配置と側で分ける）。off なら値を捨てる（隠していた本文の枠はそのまま）。
    // 全面でなければ何も変えない。full を渡したときも何も変えない。
    [[nodiscard]] EditorState without_full_preview(PreviewPlacement placement) const;
    // Esc の戻り先（全面の前の見せ方・off か side）。
    [[nodiscard]] PreviewPlacement full_preview_return() const noexcept;

  private:
    // もう 1 つの本文の枠が見ている文書の解決の 1 本（other_pane_state と other_pane_text）。
    // 値なし: 本文の枠でない・帯に無い・まだ読んでいない。値の nullptr: 操作中の文書と同じ文書。
    // それ以外は脇の読み込み済みの束（状態が持つ間は生きている）。
    [[nodiscard]] std::optional<const DocumentState *> other_pane_document() const;
    EditorState(core::Appearance appearance, core::EditMode mode, DocumentState untitled);
    // 置く・広げるの 1 対（決定 2）。脇の束と欄の両方を知るのはこの 2 つと、上の with_switched /
    // with_new_tab / with_closed / with_walked だけである。
    [[nodiscard]] std::shared_ptr<const DocumentState> parked_active() const;
    [[nodiscard]] ParkedTab moved_tab(const std::shared_ptr<const DocumentState> &bundle,
                                      const core::FilePath &from, const core::FilePath &to) const;
    [[nodiscard]] ParkedTab moved_tab(const std::shared_ptr<const UnloadedDocument> &unloaded,
                                      const core::FilePath &from, const core::FilePath &to) const;
    void spread(const DocumentState &tab);
    // 帯の位置 position（アクティブではない）の脇の列の添字。
    [[nodiscard]] std::size_t parked_index_of(std::size_t position) const noexcept;
    // 帯の位置 position（アクティブではない）が読み込み済みなら、その束。
    [[nodiscard]] std::optional<std::shared_ptr<const DocumentState>>
    loaded_at(std::size_t position) const;
    // 帯の位置 position の読み込み済みの束 target を広げる（使った順は触らない）。with_switched と
    // with_walked の共通。spread は読み込み済みの束しか受けない（ADR 0059 の決定 5）。
    [[nodiscard]] EditorState switched_to(std::size_t position, const DocumentState &target) const;
    // アクティブを使った順の先頭へ動かし、歩きを終える。使った順を直す 3 か所の締め。
    void touch_active();
    // アクティブの今の表示を PaneView にする（with_split と with_pane_swapped の共通）。
    [[nodiscard]] PaneView active_pane() const;
    // view の表示の欄（キャレット・affinity・スクロール・欲しい列）を欄に広げる。
    void spread_pane(const PaneView &view);
    // もう 1 つの枠が tab を出していれば、アクティブの文書の先頭へ向け直す（決定
    // 5）。閉じたタブと、 本文が丸ごと替わるアクティブ（with_opened）の 2 か所。
    void restart_other_showing(AutosaveId tab);
    // 本文の Tab の幅を文書に効く値に合わせる（#2463）。変えたら真。本文・文書・設定を置く道は
    // どれも refresh_vim_text を通るので、呼ぶのはそこの 1 か所。
    bool fit_tab_stop();
    // 脇に置く束の本文の Tab の幅を、その文書に効く値に合わせる（分割の枠が束を読むので置くときに
    // 済ませる）。
    [[nodiscard]] DocumentState fitted(DocumentState bundle) const;
    // 設定の既定の Tab の幅が変わった後に、幅の変わる束だけを置き直す（ほかは同じ参照のまま）。
    void refit_parked();
    // vim_text_ を今のモード・旗・本文に合わせる（決定 7）。text_changed が偽で除くかどうかも
    // 変わらなければ作り直さない。
    void refresh_vim_text(bool text_changed);

    core::TextBuffer text_;
    core::Selection selection_;
    core::EditHistory history_;
    ScrollState scroll_;
    core::CaretAffinity caret_affinity_ = core::CaretAffinity::leading;
    core::DisplayForm display_ = core::DisplayForm::text;
    core::Language language_ = core::Language::plain;
    bool syntax_enabled_ = true;
    DisplayInquiry display_inquiry_ = DisplayInquiry::unjudged;
    DisplayInquiryCause inquiry_cause_ = DisplayInquiryCause::opening;
    bool display_question_ = false;
    std::optional<OutsideQuestion> outside_question_;
    core::Appearance appearance_;
    core::EditMode mode_;
    core::DisplayLanguage display_language_ = core::DisplayLanguage::japanese;
    core::VimWhichWrap vim_which_wrap_flags_ = core::vim_default_which_wrap;
    core::VimState vim_;
    Document document_;
    core::VimMarks vim_marks_{};
    VimEndOfLine vim_eol_{};
    // 通常モードから Vim のモードへ入った回数（窓全体で 1 つ）。置いた束の旗を決め直すかを見る。
    std::uint64_t vim_entries_ = 0;
    // 最後の改行を除いた本文（vim_text の正本・除かない間は空）。
    std::shared_ptr<const core::TextBuffer> vim_text_;
    // INSERT の補完の語の表（ADR 0169 の決定 1）。写しは共有の参照だけ（WordTable の約束）。
    std::optional<core::WordTable> words_;
    SharedDiagnostics diagnostics_;
    std::uint64_t diagnostics_version_ = 0;
    core::DiagnosticsCount diagnostics_count_ = core::DiagnosticsCount::complete;
    DiagnosticsOrigin diagnostics_origin_ = DiagnosticsOrigin::language_server;
    std::optional<core::Composition> composition_;
    std::optional<FileFailure> last_failure_;
    // 設定は窓全体で 1 つの不変の値で、変えるのは with_settings だけ。状態の写しは参照を 1 本
    // 増やすだけにする（#2307・explorer_ や find_ と同じ形）。null にならない。
    std::shared_ptr<const core::EditorSettings> settings_;
    core::ThemeCatalog themes_ = core::ThemeCatalog::builtins();
    std::optional<SettingsIssue> settings_failure_;
    std::optional<CommandInput> command_input_;
    std::optional<core::DisplayText> command_message_;
    std::vector<DocumentReading> readings_;
    std::optional<SearchPreview> search_preview_;
    bool visual_command_line_ = false;
    bool command_register_wait_ = false;
    core::InputHistory ex_history_ = core::InputHistory::empty();
    core::InputHistory search_history_ = core::InputHistory::empty();
    // 木は大きくなり得るので、状態の写し（with_* のたび）で複製しない不変の束で持つ（ADR 0056 の
    // 脇のタブと同じ形）。
    std::shared_ptr<const ExplorerState> explorer_ = std::make_shared<const ExplorerState>();
    // 状態は打鍵ごとに写るので、語の文字列は共有して写さない（explorer_ と同じ形）。
    std::shared_ptr<const FindState> find_ = std::make_shared<const FindState>();
    std::vector<core::VimKey> key_map_pending_;
    std::vector<ParkedTab> parked_;
    std::size_t active_ = 0;
    std::vector<AutosaveId> autosave_ids_{AutosaveId{0}};
    std::uint64_t next_autosave_id_ = 1;
    std::uint64_t tab_switches_ = 0;
    core::TabRecency recency_ = core::TabRecency::single();
    std::optional<AutosaveId> transient_;
    bool tab_walk_ = false;
    bool closing_ = false;
    std::optional<std::size_t> close_request_;
    std::optional<core::EditorOperation> operation_request_;
    std::optional<TabSweep> tab_sweep_request_;
    std::optional<WindowQuit> window_quit_;
    std::int32_t title_bar_width_ = 0;
    std::int32_t tab_scroll_ = 0;
    std::optional<core::TitleBarTarget> hovered_;
    TabTipPhase tab_tip_ = TabTipPhase::hidden;
    LanguageAnswers language_answers_;
    std::optional<LinkCardView> link_card_;
    PreviewTableScrolls table_scrolls_;
    std::optional<PreviewTableGrip> table_grip_;
    std::optional<std::size_t> table_hovered_;
    SplitState split_;
    // 全面のプレビューと、全面の前の見せ方・側の配置と側と境界の比（Esc で戻す・ADR 0155 の改訂
    // 15・16・比は #1973）。
    std::optional<PreviewView> full_preview_;
    PreviewPlacement full_return_ = PreviewPlacement::off;
    core::SplitLayout full_return_layout_ = core::SplitLayout::vertical;
    core::PaneSide full_return_side_ = core::PaneSide::first;
    core::SplitShare full_return_share_{};
};
} // namespace nenenib::application
