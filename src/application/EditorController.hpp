#pragma once

#include "AppearancePort.hpp"
#include "AutosaveId.hpp"
#include "AutosaveLedger.hpp"
#include "AutosaveRemnant.hpp"
#include "AutosaveStep.hpp"
#include "BookmarkTarget.hpp"
#include "CaretMotion.hpp"
#include "CheckOutsideChanges.hpp"
#include "ClipboardPort.hpp"
#include "ClosingTagInsert.hpp"
#include "CodePagePort.hpp"
#include "CommandChoice.hpp"
#include "CommandEdit.hpp"
#include "CommandPalette.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionDirection.hpp"
#include "CompletionEditPlan.hpp"
#include "CompletionEntry.hpp"
#include "CompletionList.hpp"
#include "CompletionNoteAnswer.hpp"
#include "CompletionNoteText.hpp"
#include "CompletionNoteTick.hpp"
#include "CompletionNoteTimer.hpp"
#include "CompletionOpening.hpp"
#include "CompletionSession.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "CompositionView.hpp"
#include "ContextMenuItem.hpp"
#include "ContextMenuMode.hpp"
#include "ContextMenuOpen.hpp"
#include "ContextMenuView.hpp"
#include "DetectedText.hpp"
#include "Diagnostic.hpp"
#include "DiagnosticCommand.hpp"
#include "DiagnosticsCount.hpp"
#include "DiskState.hpp"
#include "DisplayInquiry.hpp"
#include "DisplayInquiryCause.hpp"
#include "DisplayLanguage.hpp"
#include "Distribution.hpp"
#include "Document.hpp"
#include "DocumentFormatKind.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadOutcome.hpp"
#include "DocumentReadProgress.hpp"
#include "DocumentReading.hpp"
#include "DocumentState.hpp"
#include "DocumentView.hpp"
#include "Edit.hpp"
#include "EditBoundary.hpp"
#include "EditHistory.hpp"
#include "EditLines.hpp"
#include "EditTrace.hpp"
#include "EditorDelivery.hpp"
#include "EditorFrame.hpp"
#include "EditorIntent.hpp"
#include "EditorOperation.hpp"
#include "EditorPorts.hpp"
#include "EditorState.hpp"
#include "EmmetExpansion.hpp"
#include "EmmetSyntax.hpp"
#include "ExClipboardRequest.hpp"
#include "ExDelmarksRequest.hpp"
#include "ExDisplayLanguageRequest.hpp"
#include "ExDocumentRequest.hpp"
#include "ExFormatRequest.hpp"
#include "ExLanguageRequest.hpp"
#include "ExLineRequest.hpp"
#include "ExLspRequest.hpp"
#include "ExMapRequest.hpp"
#include "ExPaletteRequest.hpp"
#include "ExPreviewRequest.hpp"
#include "ExPrintRequest.hpp"
#include "ExResult.hpp"
#include "ExRootRequest.hpp"
#include "ExSyntaxRequest.hpp"
#include "ExTabRequest.hpp"
#include "ExViewRequest.hpp"
#include "ExWindowCommand.hpp"
#include "ExWindowState.hpp"
#include "ExplorerAction.hpp"
#include "ExplorerEntry.hpp"
#include "ExplorerFolder.hpp"
#include "ExplorerKeyKind.hpp"
#include "ExplorerRow.hpp"
#include "ExplorerRowView.hpp"
#include "ExplorerView.hpp"
#include "ExplorerWidth.hpp"
#include "FileBookmarks.hpp"
#include "FileEntryFailure.hpp"
#include "FileFailure.hpp"
#include "FileIdentity.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileStamp.hpp"
#include "FileStampBatch.hpp"
#include "FileWriteMode.hpp"
#include "FindPhase.hpp"
#include "FinderPreview.hpp"
#include "FinderPreviews.hpp"
#include "FolderBatch.hpp"
#include "FolderBookmarks.hpp"
#include "FontFamilies.hpp"
#include "FontSize.hpp"
#include "FormattedSpan.hpp"
#include "FoundLanguageServer.hpp"
#include "GhostText.hpp"
#include "GridLineMarks.hpp"
#include "GridRowView.hpp"
#include "GridTally.hpp"
#include "HistoryDirection.hpp"
#include "IdlePlayKind.hpp"
#include "IdlePlayRun.hpp"
#include "IdlePlayTick.hpp"
#include "IdlePlayTimer.hpp"
#include "IdlePlayView.hpp"
#include "IdleWait.hpp"
#include "ImageOutcome.hpp"
#include "IndentShift.hpp"
#include "IntentMark.hpp"
#include "JsonValue.hpp"
#include "KeyMap.hpp"
#include "KeyPress.hpp"
#include "LandingPlace.hpp"
#include "Language.hpp"
#include "LanguageAnswers.hpp"
#include "LanguageCodeActions.hpp"
#include "LanguageDefinition.hpp"
#include "LanguageFormatting.hpp"
#include "LanguageQueryKind.hpp"
#include "LanguageRename.hpp"
#include "LanguageRenameTarget.hpp"
#include "LanguageRootGap.hpp"
#include "LanguageServerDocument.hpp"
#include "LanguageServerLink.hpp"
#include "LanguageServerRowState.hpp"
#include "LanguageServerRowView.hpp"
#include "LanguageServerSlot.hpp"
#include "LanguageServerTrouble.hpp"
#include "LanguageServers.hpp"
#include "LanguageSymbols.hpp"
#include "LexState.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LineView.hpp"
#include "LinkCardView.hpp"
#include "LspCodeAction.hpp"
#include "LspCommand.hpp"
#include "LspCompletionList.hpp"
#include "LspEditContext.hpp"
#include "LspFileEdits.hpp"
#include "LspLanding.hpp"
#include "LspLocation.hpp"
#include "LspNotification.hpp"
#include "LspPosition.hpp"
#include "LspProgressValue.hpp"
#include "LspRequest.hpp"
#include "LspRequestContext.hpp"
#include "LspRequestKind.hpp"
#include "LspResponse.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "LspWorkspaceEdit.hpp"
#include "LspWorkspaceEditFailure.hpp"
#include "MapTimer.hpp"
#include "MarkupPlace.hpp"
#include "MinimapCache.hpp"
#include "NibrcChange.hpp"
#include "NibrcCheckTick.hpp"
#include "NibrcFailure.hpp"
#include "NibrcOverlay.hpp"
#include "NibrcRewrite.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenCustomization.hpp"
#include "OpenFailureReply.hpp"
#include "OpenLanguageServerLog.hpp"
#include "OpenNibrcLine.hpp"
#include "OpenRequest.hpp"
#include "OpenSnippetFolder.hpp"
#include "OpenedAs.hpp"
#include "OpenedDocument.hpp"
#include "OpenedRevision.hpp"
#include "OutsideChange.hpp"
#include "OutsideCheck.hpp"
#include "OutsideRead.hpp"
#include "PaletteDiagnostic.hpp"
#include "PaletteFolder.hpp"
#include "PaletteOrigin.hpp"
#include "PaletteProjectSearch.hpp"
#include "PaletteReference.hpp"
#include "PaletteVimMark.hpp"
#include "PaneSide.hpp"
#include "PaneSizing.hpp"
#include "PaneSource.hpp"
#include "PaneSplit.hpp"
#include "PendingLspContext.hpp"
#include "PendingLspRequest.hpp"
#include "PiecesTop.hpp"
#include "PointerClicks.hpp"
#include "PreviewAnchor.hpp"
#include "PreviewFullRoute.hpp"
#include "PreviewKey.hpp"
#include "PreviewPlacement.hpp"
#include "PreviewRequest.hpp"
#include "PreviewSnippet.hpp"
#include "ProjectHitLanding.hpp"
#include "ProjectHitRow.hpp"
#include "ProjectSearchBatch.hpp"
#include "ProjectSearchView.hpp"
#include "RefreshExplorer.hpp"
#include "ReloadDocument.hpp"
#include "ReloadSnippets.hpp"
#include "RenameAsked.hpp"
#include "ReplayLevel.hpp"
#include "ReplayRounds.hpp"
#include "ResizePane.hpp"
#include "ResizeSplit.hpp"
#include "RetabIndent.hpp"
#include "RunExplorerAction.hpp"
#include "SaveEveryTab.hpp"
#include "ScrollState.hpp"
#include "SelectionAnchoring.hpp"
#include "ServerEditFile.hpp"
#include "ServerEditOrigin.hpp"
#include "ServerErrorOutput.hpp"
#include "ServerEvent.hpp"
#include "ServerExited.hpp"
#include "ServerFailed.hpp"
#include "ServerLaunch.hpp"
#include "ServerMessage.hpp"
#include "ServerStarted.hpp"
#include "Session.hpp"
#include "SettingsOpen.hpp"
#include "SettingsSection.hpp"
#include "SettingsSubject.hpp"
#include "SettingsView.hpp"
#include "ShiftIndent.hpp"
#include "ShownSizeMemo.hpp"
#include "SignatureTip.hpp"
#include "SnippetSession.hpp"
#include "SnippetVariable.hpp"
#include "SplitExtent.hpp"
#include "SplitLayout.hpp"
#include "SplitState.hpp"
#include "StartEntry.hpp"
#include "StartLists.hpp"
#include "StartScreenView.hpp"
#include "SubstituteQuestion.hpp"
#include "SubstituteReply.hpp"
#include "SyntaxStateCache.hpp"
#include "TabMissReason.hpp"
#include "TabNamePart.hpp"
#include "TabReach.hpp"
#include "TabTipTimer.hpp"
#include "TextBuffer.hpp"
#include "TextCaret.hpp"
#include "TextDrag.hpp"
#include "TextDragPhase.hpp"
#include "TextDropView.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "TitleBarInput.hpp"
#include "ToggleRestoreWindow.hpp"
#include "ToggleRootBookmark.hpp"
#include "ToggleZen.hpp"
#include "TrashOutcome.hpp"
#include "TrashQuestion.hpp"
#include "TypedVimSound.hpp"
#include "TypingSound.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundCues.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundState.hpp"
#include "UiMessage.hpp"
#include "UnloadedDocument.hpp"
#include "UserSnippet.hpp"
#include "UserSnippetBook.hpp"
#include "VimBlockEdit.hpp"
#include "VimBlockRange.hpp"
#include "VimChange.hpp"
#include "VimCharacter.hpp"
#include "VimConfirmSubstitute.hpp"
#include "VimDiagnosticCommand.hpp"
#include "VimDocumentCommand.hpp"
#include "VimEditorView.hpp"
#include "VimEffect.hpp"
#include "VimKey.hpp"
#include "VimKeySource.hpp"
#include "VimKeysChoice.hpp"
#include "VimKeysQuestion.hpp"
#include "VimLineMarks.hpp"
#include "VimMapMode.hpp"
#include "VimMarkPosition.hpp"
#include "VimMarks.hpp"
#include "VimPattern.hpp"
#include "VimPointerPress.hpp"
#include "VimRecordedKeys.hpp"
#include "VimRegister.hpp"
#include "VimRepeatFailure.hpp"
#include "VimReplay.hpp"
#include "VimReplayKind.hpp"
#include "VimRowSpan.hpp"
#include "VimSearchDirection.hpp"
#include "VimSearchPattern.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimStepSource.hpp"
#include "VimViewCommand.hpp"
#include "VisualTextView.hpp"
#include "WindowActivated.hpp"
#include "WindowMemory.hpp"
#include "WindowQuit.hpp"
#include "WrittenFile.hpp"
#include "ZenCharacterCount.hpp"
#include "ZenMode.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <expected>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
// ミニマップが最後に送った位置（先頭の行と、その行の中の画面行・ADR 0171 の決定 10 の追補）。
using MinimapAt = std::pair<core::LineNumber, std::size_t>;

// 状態遷移はここだけ（ARC-004 / ARC-011）。UI は apply の返す EditorDelivery を写す。
// 意図は閉じた和型で、std::visit の写し先が足りなければコンパイルが落ちる（CPP-002 / ADR 0009）。
class EditorController final
{
  public:
    // 起動引数のファイルは順にタブで開く（ADR 0056 の決定 13）。どれも通常の OpenDocument を通る。
    // distribution は製品の形で、合成ルートが起動時に 1 回 OS に問うた値（ADR 0178 の追補 #1809）。
    // typing_sounds はこのビルドにタイプライターの音が入っているかの、ビルドで決まる値（ADR 0211 の
    // 決定 1）。
    EditorController(EditorPorts ports, core::Distribution distribution,
                     core::TypingSoundMaterial typing_sounds,
                     const std::vector<OpenDocument> &initial = {});
    [[nodiscard]] EditorDelivery apply(const EditorIntent &intent);
    // 試験が意図を流して完全な描画値を読む薄い組み合わせ（ADR 0084）。
    [[nodiscard]] EditorFrame apply_frame(const EditorIntent &intent);
    // 本文の行を作らず、現在状態の共通反映欄だけを所有値として読む（ADR 0084）。
    [[nodiscard]] EditorDelivery delivery() const;
    // composition の有無だけを読む。本文と入力行のどちらに載せるかには依らない。
    [[nodiscard]] bool is_composing() const noexcept;
    // 開いたままの IME の変換を捨てている途中か（ADR 0210 の決定 3・ui が変換の終わりを送る）。
    [[nodiscard]] bool dropping_composition() const noexcept;
    // frame と同じ tab_views の薄い入口。本文の行は作らない。
    [[nodiscard]] std::vector<DocumentView> documents() const;
    [[nodiscard]] std::optional<CommandPaletteView> command_palette_view() const;
    // 面の配置へ渡す置き方（ADR 0189 の決定 1・2）。面が閉じている・欄を持たない出どころは off。
    [[nodiscard]] core::FinderPreview palette_placement() const noexcept;
    // 面の表示値にプレビュー欄の中身を載せるか（決定 1・レビュー V-1792 の 2）。置き方が off か、
    // 寸法が届いた窓で入らずに off で描くなら偽（面の打鍵の道で描かない欄の窓を作らない）。
    [[nodiscard]] bool preview_drawn(core::FinderPreview placement) const noexcept;
    // 試験の harness が Vim の鍵を 1 つ打つ口（ADR 0048 の決定 8）。窓の VimKeyPress と違い、
    // 入力行が開いていれば再生と同じ command_key の写しで入力行へ入る。
    [[nodiscard]] EditorFrame press_vim_key(const core::VimKey &key);
    // fixture の harness が :normal! の意味で流す口（Issue #230）。鍵を順に press_vim_key と
    // 同じに流し、鍵が閉じた失敗で終わったら残りの鍵を流さない。窓で打った鍵は失敗しても
    // 次の鍵が走るので、この口は通らない。各鍵の後に追従を解決する（Vim の
    // update_topline・#1154）。キーが尽きた所か失敗で打ち切った所が INSERT なら、:normal! と
    // 同じく Esc で終える（#1246・#2488）。
    [[nodiscard]] EditorFrame press_vim_keys(std::span<const core::VimKey> keys);
    [[nodiscard]] EditorFrame frame();
    [[nodiscard]] bool command_line_active() const noexcept;
    // 通常モードの「検索: 」が開いているか（F3 / Shift+F3 を当たりへの移動にする・ADR 0174 の
    // 決定 6）。
    [[nodiscard]] bool find_line_active() const noexcept;
    // Vim の `:` `/` `?` の行が開いているか（#2192）。窓の Shift+← / Shift+→ を語の左右にし、
    // Ctrl+J を Enter にするのはこの行だけ（通常モードの入力行は Windows の標準のまま・D82）。
    [[nodiscard]] bool vim_command_line_active() const noexcept;
    // Vim の NORMAL / VISUAL が `Ctrl-w` の次の鍵（窓の命令）を待っているか（ADR 0148 の
    // 2026-12-25 の追補・#2219）。真の間だけ、窓は Ctrl と一緒に押した文字の鍵を操作の表より先に
    // engine へ送る。入力行とエクスプローラーに焦点がある間は偽。
    [[nodiscard]] bool vim_window_waits() const noexcept;
    [[nodiscard]] bool command_palette_active() const noexcept;
    // 本文の右クリックのメニューが開いているか（ADR 0078 の追補 #1051）。窓が鍵とマウスの行き先を
    // 決めるための安い読みで、frame を作らない。
    [[nodiscard]] bool context_menu_active() const noexcept;
    // プレビューのリンクの札が出ているか（施主決定 D106・#1869 の段 L2）。窓が Enter・Esc・
    // Ctrl+C と押しの行き先を決めるための安い読みで、frame を作らない（frame の link_card と同じ
    // 判定）。
    [[nodiscard]] bool link_card_active() const;
    // 設定の面が開いているか（ADR 0170 の 2026-11-18 の追補 2）。窓が鍵の行き先を決めるための安い
    // 読みで、frame を作らない（鍵の振り分けは ui の工程）。
    [[nodiscard]] bool settings_open() const noexcept;
    // Vim のモードの鍵の問いの面が開いているかと、その状態（ADR 0210・同じ安い読み）。
    [[nodiscard]] bool vim_keys_question_open() const noexcept;
    [[nodiscard]] const std::optional<VimKeysQuestion> &vim_keys_question() const noexcept;
    // いま重なる鍵がどちらに効くか（ADR 0210 の決定 2）。engine が次の 1
    // 字を待っている間と面に焦点が ある間は、答えに依らず Vim の側。窓は鍵のたびにこの値を core
    // の鍵の表へ渡す。
    [[nodiscard]] core::VimKeysChoice vim_keys_in_effect() const noexcept;
    // 起動画面の遊びの演出が出ているか（止めてから戻る約 0.15 秒も含む・ADR 0203 の決定 5）。窓が
    // 押しを捨てるかを決める安い読みで、frame を作らない。
    [[nodiscard]] bool idle_play_running() const noexcept;
    // 文字の掴みの段（#2186 の段 1）。掴んでいなければ値なし。窓がマウスの動きと離しの行き先を
    // 決める安い読みで、frame を作らない。
    [[nodiscard]] std::optional<TextDragPhase> text_drag_phase() const noexcept;
    // 設定の面の選ぶ欄の一覧が開いているか（#1926・レビュー
    // R1）。右クリック・ホイール・窓の大きさ・
    // マウスの動きの行き先を、最後に描いた配置ではなく状態から決めるための安い読み。
    [[nodiscard]] bool settings_choice_open() const noexcept;
    // 設定の面の表示値（開いていなければ値なし）。frame に載る値と同じで、窓が鍵とマウスの後に
    // 焦点の行と送りを読む口（本文の frame を作らない・#1836）。
    [[nodiscard]] std::optional<SettingsView> settings_view() const;
    // 開いているメニューの選んでいる行（マウスの動きのたびに窓が比べる安い読み）。
    [[nodiscard]] std::optional<std::size_t> context_menu_highlighted() const noexcept;
    // 補完の面が見えているか（ADR 0190 の決定 5）。窓が上下・Enter・Tab・Esc の行き先を決めるための
    // 安い読みで、frame を作らない。completion_open は面の状態があるか（LSP の答えを待っていて
    // まだ見えていない面を含む・窓が非アクティブになったときに閉じるかを決める）。
    [[nodiscard]] bool completion_active() const noexcept;
    [[nodiscard]] bool completion_open() const noexcept;
    // 説明の欄の字の列を整えた回数（#2337・試験が「答えの全件でなく選んだ 1 件だけ」を数える）。
    [[nodiscard]] std::size_t completion_notes_made() const noexcept
    {
        return completion_notes_made_;
    }
    // 操作の鍵をこの操作に渡すか（#2366）。偽は鍵の口で今は何もしない操作で、窓は表に無い鍵と
    // 同じに後ろへ流し、意図を送らない（Ctrl+E の Emmet は鍵で広げる言語でスイッチ emmet が
    // オンのときだけ・Vim の INSERT では `Ctrl+Y ,` と同じ場面だけ・F1 の一覧からはいつでも）。
    [[nodiscard]] bool takes_operation_key(core::EditorOperation operation) const noexcept;
    // Tab の Emmet（#2366）と閉じタグ（#2419）が場所を見るために本文を字句器へ通した回数（試験が
    // 「安い断りの後だけ・1 回」を数える）。
    [[nodiscard]] std::size_t markup_place_lexes() const noexcept
    {
        return markup_place_lexes_;
    }
    // key で確定する候補の確定が本文を変えるか（面が見えていなければ偽・#1844 の L1）。
    // 窓が Enter と Tab を面へ送るかを決める安い読みで、偽なら窓は面を閉じて鍵を本文へ通す。
    // 打鍵で自動に開いて使う人がまだ選んでいない面の Enter は偽（#1971）。
    [[nodiscard]] bool completion_commits(CompletionCommitKey key) const;
    // Vim の INSERT で補完の面が見えていて、↑↓・PageUp / PageDown を面の行を選ぶ意図 StepCompletion
    // で送るか（#2024）。map の左辺の待ち・変換中・入力行の間は偽（鍵は今までどおり Vim へ）。
    [[nodiscard]] bool completion_takes_arrows() const noexcept;
    // 穴埋めの途中か（ADR 0200 の 2026-12-11 の追補・#2258）。窓が Vim のモードの Shift+Tab を
    // ShiftIndent で送るかを決める安い読み（ほかの Shift+Tab は今までどおり Tab の文字）。
    [[nodiscard]] bool snippet_active() const noexcept;
    // 穴埋めの状態（試験と frame が読む・無ければ nullptr）。
    [[nodiscard]] const SnippetSession *snippet() const noexcept;
    // スニペットの本文 body（LSP のスニペットの文法）を文書の range に入れて穴埋めを始める入口の
    // 1 本（#2258）。言語サーバーの答えに依らない（自分で登録するスニペット #2182 と Emmet
    // の跳び先が ここに載る）。入れるのは replace の 1 回（undo の 1 単位）で、2 行目からは range
    // の始まりの 行の字下げと文書の改行の形にする。スイッチ snippets
    // がオフなら印を外した平文を入れるだけ。
    void insert_snippet(const core::OffsetRange &range, std::string_view body);
    // 帯のタブの退避番号の並び（帯の順）とアクティブなタブの位置（ADR 0078 の追補 #1790）。窓が
    // 「ほかのタブを閉じる」「右のタブを閉じる」で次に閉じるタブを引き直す安い読みで、frame を
    // 作らない。
    [[nodiscard]] const std::vector<AutosaveId> &tab_ids() const noexcept;
    [[nodiscard]] std::size_t active_tab() const noexcept;
    // エクスプローラーの面に焦点があるか（ADR 0162 の決定 4・E4 で足した口）。窓が鍵の行き先を
    // 決めるための安い読みで、frame を作らない。面が消えていれば偽。
    [[nodiscard]] bool explorer_focused() const noexcept;
    // 面の表示値（決定 3・8）。窓が押した行の木の位置（first_visible を足す）を決めるための口で、
    // frame の本文の行は作らない（command_palette_view と同じ形）。面が消えていれば値なし。
    [[nodiscard]] std::optional<ExplorerView> explorer_view() const;
    // 起動画面の表示値（ADR 0172 の決定 4・5）。窓が押した行と離した行を決める口で、
    // frame の本文の行は作らない（explorer_view と同じ形・押しと離しのときだけ呼ぶ）。
    // 出ていなければ値なし。
    [[nodiscard]] std::optional<StartScreenView> start_screen() const;
    // 出ている面の幅の求め（ADR 0162 の追補 D78）。ドラッグの間はその幅、ほかは設定
    // explorer_width。
    // 面が消えていれば値なし。窓が境の当たり・面と本文の配置を引く安い読みで、frame を作らない
    // （マウスの動くたびに呼ばれる）。frame の ExplorerView.width と同じ値。
    [[nodiscard]] std::optional<core::ExplorerWidth> explorer_width() const noexcept;
    // マウスを載せた面の画面の行（HoverExplorer.line と同じ値・#1390）。窓がマウスの動くたびに
    // 「変わったか」を見る安い読みで、frame を作らない（title_bar_input の hovered と同じ形）。
    [[nodiscard]] std::optional<std::size_t> explorer_hovered() const noexcept;
    // マウスを載せたプレビューの表の横の送りの棒の表の通し番号（HoverPreviewTable.table と同じ値・
    // #1883）。窓がマウスの動くたびに「変わったか」を見る安い読みで、frame を作らない。
    [[nodiscard]] std::optional<std::size_t> preview_table_hovered() const noexcept;
    // 帯の配置の入力を状態の 4 つの値（タブの本数・アクティブの位置・送り量・マウスを載せた要素）
    // から読むだけの口。行も題名も作らない（ADR 0056 の決定 9）。窓の hit test と hover が
    // マウスの動くたびに呼ぶ。width は帯の幅（物理画素）。値は title_bar_input(frame(), ...)
    // と同じ。
    [[nodiscard]] core::TitleBarInput title_bar_input(std::int32_t width, std::uint32_t dpi) const;
    // アクティブな文書の診断の件数（ADR 0161 の決定 4）。数えるのは core::diagnostic_counts の
    // 1 本で、frame の diagnostic_counts と窓のステータスバーの hit test（status_bar_layout）が
    // 同じ値を引く。frame を作らない。
    [[nodiscard]] core::DiagnosticCounts diagnostic_counts() const;
    // アクティブな文書を受ける言語サーバーの席の 1 行（ADR 0160 の 2026-11-22 の追補・LSP 段 S8）。
    // `initialize` の答えを待つ間は「<言語>: 起動中」、running で `$/progress` の動いている
    // token があれば最後に動いたものの「<言語>: <題> <文> <百分率>%」、ほかは値なし。frame の
    // language_server_status が同じ値を引く。lsp がオフで子が居なければ欄を 1 つ読むだけで値なし。
    // frame を作らない。
    [[nodiscard]] std::optional<core::DisplayText> language_server_status() const;
    // アクティブな文書を言語サーバーの席が受けているか（起こしている・`initialize` を待つ・
    // running・#1950 のレビュー R3）。frame の language_server_served と窓のステータスバーの
    // hit test（status_server_item）が同じ値を引き、真の間は右端の欄の幅を変えない。lsp がオフで
    // 子が居なければ欄を 1 つ読むだけで偽。frame を作らない。
    [[nodiscard]] bool language_server_served() const;
    // 無名レジスタと Vim のモードは表示値に載らないので、fixture の再生だけがここを読む
    // （ADR 0012 の決定 7）。状態を変える口はここには無い。
    [[nodiscard]] const core::VimState &vim_state() const noexcept;
    // INSERT の Ctrl-n / Ctrl-p の候補の列（ADR 0169 の決定 1・2）。アクティブな文書の語の表が
    // 無ければ（1 MiB 以下なら）ここで 1 回作って状態に置き（表を作るのはこの 1 か所・設計席の追補
    // 2026-11-18）、キャレットで insert_completion_list を呼ぶ。面と鍵（#1008 の段 B）が呼ぶ口。
    [[nodiscard]] core::CompletionList insert_completion(core::CompletionDirection direction);
    // アクティブな文書の語の表（作っていなければ空）。性質の試験が「状態の表＝本文から作り直した
    // 表」を確かめるための読む口で、状態を変えない。
    [[nodiscard]] const std::optional<core::WordTable> &word_table() const noexcept;
    // `@` の再生の中で `map` の左辺の途中まで読んで待った回数（起動からの累計・#1312）。性質の
    // 試験が待ちと flush の道を通ったことを確かめるための口で、状態を変えない。
    [[nodiscard]] std::size_t replay_waits() const noexcept;
    // 再生の列へ積んだ周の数（起動からの累計・#1341・`.` の再生も 1 周に数える）。`[count]@a` は
    // 1 周ずつ積むので、巨大な回数でも鍵が失敗した所で止まったことを、時計を読まずに数で確かめる
    // ための口。
    [[nodiscard]] std::size_t replay_rounds() const noexcept;
    // 再生の鍵の数の上限を置き換える試験の口（#1351）。製品は呼ばない（既定は
    // core::vim_replay_key_limit）。Debug で 100,000 鍵を流すと 1 件 80 秒かかるので、契約は小さい
    // 上限で境を確かめる。知らせの文は製品の値のまま変えない。
    void limit_replay_keys(std::size_t limit) noexcept;
    // Ctrl+Tab で歩いている間だけ真（ADR 0058 の決定 4）。窓が Ctrl を離したとき・フォーカスを
    // 失ったときに SettleRecentTab を送るかを決めるための口で、状態の 1 欄を読むだけ。
    [[nodiscard]] bool tab_walking() const noexcept;
    // 枠の配置と操作中の枠の側（ADR 0148 の決定 8）。窓がマウスの点の下の枠と、本文の行数を
    // 数える枠（pane_layouts の片側）を引くための口で、状態の 1 欄を読むだけ。
    [[nodiscard]] const SplitState &split() const noexcept;
    // 配置と境界の比と枠ごとの行番号の欄の桁を畳んだ値（pane_layouts の引数・ADR 0148 の
    // 2026-11-22 の追補・#1936）。状態の 2 欄と pane_gutters を読むだけで、行を歩かない。
    [[nodiscard]] core::PaneSplit pane_split() const;
    // 枠ごとの行番号の欄の桁（#1936）。操作中の枠は今の文書、もう 1 つの本文の枠はその文書の
    // 行数（TextBuffer::line_count）を gutter_digits に通す。プレビューの枠・まだ読んでいない文書は
    // 5 桁。窓の当たりと行数（pane_split）と描画（frame の gutters）が読む 1 本。
    [[nodiscard]] core::PaneGutters pane_gutters() const;
    // 見えている字の大きさ（shown_settings と同じ値・焦点の候補が見せていればその値・ADR 0150 の
    // 2026-12-01 の追補の決定 2）。窓がマウスの動くたびに本文の枠の配置を引く口で、delivery も
    // frame も作らない（入力行が閉じていれば保存した値を読むだけ）。
    [[nodiscard]] core::FontSize font_size() const;
    // 枠の「広げる / 狭める」の 1 回分の升の数（設定の `pane_resize_step`・#1972）。窓が F1 の操作
    // widen_pane / narrow_pane の PaneSizing を作る口で、状態の 1 欄を読むだけ。
    [[nodiscard]] std::int32_t pane_resize_step() const noexcept;
    // プレビューの見せ方（ADR 0155 の改訂 15）。窓が tick
    // のタイマー・クリック・ホイールを決める口で、 状態を読むだけ。
    [[nodiscard]] PreviewPlacement preview_placement() const noexcept;
    // ミニマップを出すか（ADR 0171 の決定 1）。窓が本文の枠の幅を数えるのと、出した・消したときに
    // 寸法を送り直すのに読む口。設定（sync_minimap が置いた 1 欄）がオンで、全面プレビューでない
    // とき（本文が隠れている間は面を出さない・レビュー L6）。Zen の間も出さない（ADR 0208 の決定
    // 3）。frame の minimap と同じ条件。
    [[nodiscard]] bool minimap_shown() const noexcept;
    // Zen か（ADR 0208 の決定 1）。窓が本文の枠・帯・ステータスの配置を Zen
    // の関数へ分けるのに読む口。
    [[nodiscard]] core::ZenMode zen() const noexcept;
    // 押した鍵が押しっぱなしの自動の繰り返しか（WM_KEYDOWN の前の状態のビット）。ui が鍵を送る前に
    // 毎回置く。連打の Esc は Zen を出る数に入れず（次の意図の入口で読んで消す・ADR 0208 の決定
    // 7）、繰り返しの鍵はタイプライターの音を間引く（次の鍵まで残す・ADR 0211 の決定 4）。
    // pressed_at はそのキーの通知の時刻（32 bit で巡る ms・起点に意味は無く、差だけを使う）。
    void hold_key(KeyPress press, std::uint32_t pressed_at) noexcept;
    // 覚えた打鍵の音を鳴らす（ADR 0211 の決定 4）。窓が frame を画面に出した直後に毎回呼ぶ。設定が
    // オフなら真偽 1 つを読むだけで、port を呼ばない。
    void play_typing_sounds();
    // 見ているタブが、今の本文では保存を断る `.nibrc` か（D175 の (5)・#2472）。ui が閉じる確認の
    // 問いの形を選ぶために聞く。`.nibrc` の置き場でなければファイルに触れない。
    [[nodiscard]] bool nibrc_save_refused();
    // 解決済みの表示言語（ADR 0123 の追補 2026-11-13 の決定 3・#1019）。ui が自分で出す文
    // （MessageBox・ShutdownBlockReason・ファイルの選択）を引く口で、frame を作らずに読む。
    // 起動で窓を置く記録（ADR 0199 の決定 6）。「覚える」で記録があるときだけ値を持ち、ui が
    // 画面の列と一緒に core::window_fit へ渡す。window.v1 は構築の中で 1 回だけ読んである。
    [[nodiscard]] std::optional<core::WindowPlacement> window_placement() const noexcept;
    [[nodiscard]] core::DisplayLanguage display_language() const noexcept
    {
        return state_.display_language();
    }
    // アクティブな文書の本文を読むだけの口。試験が仮想桁の索引の持ち方（ADR 0140 の決定 4）を
    // 確かめるために読む。状態を変える口はここには無い。
    [[nodiscard]] const core::TextBuffer &text() const noexcept;
    // アクティブな文書の undo の履歴とマークを読むだけの口。fixture の再生が Vim の変更の印
    // （ADR 0181）を比べるために読む。
    [[nodiscard]] const core::EditHistory &history() const noexcept;
    [[nodiscard]] const core::VimMarks &vim_marks() const noexcept;
    // 前回のプロセスが残した退避（ADR 0137 の決定 6）。ui が窓を見せて最初の frame を描いた後に
    // 1 回だけ呼ぶ。port の remnants() を 1 回呼んで列を覚え、その列を返す（失敗は空）。
    // RestoreAutosave と DiscardAutosave はこの覚えた列を使い、port へもう 1 回聞かない。
    [[nodiscard]] const std::vector<AutosaveRemnant> &autosave_remnants();
    // 最後の砦（ADR 0137 の追補 #1625）。捕まえていない例外で落ちる直前に、UI スレッドの
    // std::terminate の手続きだけが 1 回呼ぶ。決定 9 と同じ退避（変わったタブの store と flush）を
    // last_resort_plan の計画で回す（意図の途中で動いたタブは書かず前の退避を残す）。一覧・履歴・
    // 読みの取消・言語サーバーには触れない（accept(EndSession) を通さない）。頼んだ退避が全部
    // 書けたら真（上限を超えて書かない文書・flush の時間切れ・書けなかった結果があれば偽）。
    [[nodiscard]] bool back_up_before_defect();
    // 描画を失って閉じる前に、保存できない見ているタブを退避に残し、残せたかを答える（ADR 0206 の
    // 2026-12-25 の追補 8）。ui がその確認の中だけで呼ぶ。普段の終わりは呼ばない。
    [[nodiscard]] bool keep_active_draft();
    // 言語サーバーへの文脈つきの要求（ADR 0190 の決定 1〜3）。段 B / C の意図（補完の面・`K`・
    // `gd`・F12）が呼ぶ口で、それまでは試験が直に呼ぶ。本体は
    // EditorControllerLanguageRequests.cpp。サーバーが running で、その能力を持ち、アクティブな
    // 文書を `didOpen` してあるときだけ、未送信の変更を流してから送り、同じ種類の古い要求は
    // `$/cancelRequest` で取り消す。送れたら真。
    // session は補完の面の通し番号、trigger はその要求を起こした `triggerCharacters` の 1 つ（手で
    // 開いたなら値なし）。
    [[nodiscard]] bool request_completion(std::uint64_t session,
                                          std::optional<std::string_view> trigger = std::nullopt);
    [[nodiscard]] bool request_hover();
    [[nodiscard]] bool request_definition();
    // 参照（#1947・ADR 0191 の決定 4）。`includeDeclaration: true`。
    [[nodiscard]] bool request_references();
    // 記号（#1955・ADR 0191 の決定 5）。今の文書の記号の一覧。
    [[nodiscard]] bool request_document_symbols();
    // 引数の情報（#1959・ADR 0191 の決定 6）。trigger は打った `triggerCharacters` の 1 文字
    // （手で頼んだら値なし）。
    [[nodiscard]] bool request_signature_help(std::optional<std::string> trigger, bool retrigger);
    // 整形（#1993・ADR 0191 の決定 7）。selection が真なら選択範囲（rangeFormatting）。
    [[nodiscard]] bool request_formatting(bool selection);
    // 文脈の照合を通った最新の答え（決定 1）。状態の 1 欄を読むだけ。
    [[nodiscard]] const LanguageAnswers &language_answers() const noexcept;
    // Ctrl+P の一覧のために参照と記号の当たりを作った数（#1958 のレビュー R1 の契約が読む）。
    [[nodiscard]] std::size_t listed_hits_made() const noexcept;
    // showcmd の VISUAL の大きさを数えた回数（#2356 のレビューの契約が読む・覚えを使った frame は
    // 数えない）。
    [[nodiscard]] std::size_t shown_sizes_counted() const noexcept;
    // アクティブな文書を受ける席の、`initialize` の答えから読んだサーバーの能力（決定 3）。段 B の
    // `triggerCharacters` の照合と試験が読む口で、受ける席が無ければ空。
    [[nodiscard]] const ServerAbilities &language_server_abilities() const
    {
        return active_language_server().abilities;
    }

  private:
    // 意図の前に 1 意図ぶんだけの表示（失敗・報せ）を消す。keeps_message は報せを残す意図。
    void begin_intent(bool keeps_message);
    // 意図の出口（ADR 0179 の決定 4-1）。プレビューのタブが保存済みでなくなっていれば固定する。
    void settle_transient();
    void forget_unkept_marks(const EditorIntent &intent);
    // エクスプローラーのダブルクリックの 2 打目（DBLCLK と続く離し）は 1 打目の知らせを消さない
    // （レビュー V-1391b の R-b・#1390・EditorControllerExplorer.cpp）。
    [[nodiscard]] bool keeps_explorer_notice(const EditorIntent &intent) const noexcept;
    // Ctrl+Tab の歩きの途中に歩きを続けない入口が来たら、写す前に確定する（ADR 0058 の決定 4）。
    // keeps_walk は歩きを続ける意図か。Vim の鍵は歩きを続けない。
    void settle_tab_walk_before(bool keeps_walk);
    void accept(const InsertText &intent);
    // 本文に文字列を入れる 1 本（打った文字と F5 の日時が共用・言語サーバーの照合もここ）。打ったと
    // きの粒の通し番号は進めない（進めるのは accept(InsertText) だけ・#1979）。
    void insert_text(const std::string &utf8);
    // タイプライターの音（ADR 0211・EditorControllerTypingSound.cpp）。設定を写した後に鳴らす種類を
    // 決め直す・準備を頼む・合図を 1 つ覚える（押しっぱなしの繰り返しは間引く）。
    void sync_typing_sound();
    void prepare_typing_sound();
    void cue_typing_sound(core::TypingSoundCue cue) noexcept;
    void play_typing_sound(core::TypingSound sound);
    // 使う人が設定の面か `:set` で今オンにしたか種類を選んだ（before
    // は変える前に鳴らしていた種類）。 準備の答えを待って、種類を選んだときは打鍵の音を 1
    // 回鳴らし、鳴らせなければ 1 行知らせる。
    void introduce_typing_sound(std::optional<core::TypingSoundKind> before) noexcept;
    // 裏の仕事の合図と 30 秒の合図（決定 3・休みと作り直し）。オフなら真偽 1 つの読みだけ。
    void collect_typing_sound();
    void rest_typing_sound();
    // Vim の INSERT で打った鍵の合図と流す前の本文の形（watched_vim_key だけが呼ぶ）と、流した後に
    // 本文が変わっていれば覚える片付け。
    [[nodiscard]] std::optional<TypedVimSound> watched_vim_sound(const core::VimKey &key) const;
    void cue_vim_sound();
    // 省略記法を展開して置き換える（#2138・ADR 0201 の決定 4・5）。展開できなければ 1 行知らせる。
    void expand_abbreviation(core::EmmetSyntax syntax);
    // 展開の本体（F1 と Vim の INSERT の `Ctrl+Y ,` の 1 本）。展開できる省略記法がキャレットの左に
    // 無ければ本文に触れず偽。
    [[nodiscard]] bool expanded_abbreviation(core::EmmetSyntax syntax);
    // 包めない理由（無ければ値なし・矩形・録画・包む字・言語・大きさの順）と、包む区間。選択が無い
    // とき（wraps_line・Vim は NORMAL と INSERT）は今の行（#2509）。
    [[nodiscard]] bool wraps_line() const noexcept;
    [[nodiscard]] std::optional<core::UiMessage> wrap_refusal() const;
    [[nodiscard]] std::optional<core::OffsetRange> wrapped_range() const;
    // 「包む省略記法: 」の確定。入力行を閉じ、今の選択を 1 回の編集で包む（undo 1 回）。空なら何も
    // しない。読めなければ本文を変えずに 1 行知らせる。
    void submit_wrap_abbreviation(const core::SearchLine &line);
    // 置き換えて跳び先へ（展開の 3 つの入口の 1 本・undo 1 回で戻る）。
    void expand_emmet(core::OffsetRange range, const core::EmmetExpansion &expansion);
    // 通常モードの Tab の Emmet（#2366・ADR 0201 の 2026-12-18 の追補 2・3）。穴埋めと自分の
    // スニペットの prefix の後・字下げの前の 1 段。スイッチ（emmet・emmettab）・言語・選択・場所
    // （markup_place）・既定か厳しい線（emmetstrict）を見て、広げたら真。
    [[nodiscard]] bool emmet_tab_took();
    // 補完の面が見えている間の Tab を Emmet に回すか（`features=emmetfirst`・D177 の (2)）。Tab が
    // 取れる省略記法で、記号を含むときだけ真。
    [[nodiscard]] bool emmet_comes_first() const;
    // Tab が取る区間と展開（取らなければ値なし）。
    [[nodiscard]] std::optional<std::pair<core::OffsetRange, core::EmmetExpansion>>
    emmet_tab_span() const;
    // Vim の INSERT の `Ctrl+Y ,`（#2321 の段 2c・ADR 0201 の 2026-12-17 の追補 4）。鍵で広げる言語
    // の文書か（打った鍵の入口の「通るかどうか」の 1 つ）・この Ctrl+Y が印を立てるか（`map` の待ち
    // に入らず engine に届き、面が見えていない）・印の後の `,` を展開で取ったか。
    [[nodiscard]] bool emmet_key_language() const noexcept;
    [[nodiscard]] bool vim_emmet_leads(const core::VimKey &key) const;
    [[nodiscard]] bool vim_emmet_took(const core::VimKey &key, bool leader);
    // INSERT のキー 2 つ（`Ctrl+Y ,` と「Windows に合わせる」の Ctrl+E・#2507）が共に通る、展開を
    // 取る場面か（言語とスイッチは見ない）と、録画中は 1 行知らせて断る展開の 1 本。
    [[nodiscard]] bool vim_emmet_ready() const noexcept;
    [[nodiscard]] bool vim_emmet_expanded();
    void accept(const MoveCaret &intent);
    void accept(const PlaceCaret &intent);
    void accept(const DeleteText &intent);
    void delete_text(const DeleteText &intent);
    void accept(const NewLine &);
    void accept(const SelectAll &);
    void accept(const CancelSelection &);
    void accept(const ClipboardAction &intent);
    void accept(const HistoryAction &intent);
    // Vim のモードの Ctrl+Z / Ctrl+Shift+Z を `u` と `Ctrl-R` の鍵で流す（#2188）。
    void history_in_vim(core::HistoryDirection direction);
    void accept(const ScrollLines &intent);
    void accept(const VisibleLines &intent);
    void accept(const SelectEditMode &intent);
    void accept(const VimKeyPress &intent);
    // 使う人が打った鍵の入口（ADR 0176 の決定 3）。Vim の `map`
    // の表を引いて、表に無い鍵はそのまま、 左辺の途中は積んで待ち、決まった鍵の列は順に
    // deliver_vim_key へ流す。表が空なら分岐 1 つで
    // deliver_vim_key。再生（`.`・マクロ・press_vim_keys）と IME の確定はここを通らない（マクロの
    // 再生は replayed_macro_key が同じ key_map_step で引く・#1312）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> typed_vim_key(const core::VimKey &key);
    // key_map_step の答えごとの写し（std::visit・答えが増えたらコンパイルが落ちる）。key は今の
    // 鍵。Emit は積んだ鍵と今の鍵の列を作って delivered_units に渡す（引く前に待ちがあれば、
    // 流して空にしたらタイマーを外す）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> typed_step(core::KeyMapPass pass,
                                                                   const core::VimKey &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> typed_step(core::KeyMapPending pending,
                                                                   const core::VimKey &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> typed_step(core::KeyMapEmit emitted,
                                                                   const core::VimKey &key);
    // 表が決めた鍵の列を単位（右辺 1 つか表に無い 1 鍵）ごとに deliver_vim_key へ流す。単位の
    // 途中の鍵が失敗したらその単位の残りを捨てる（Vim の beep_flush の FLUSH_MINIMAL・#1257）。
    // 単位を流した後に表を引くモードが変わっていたら、typed の読んでいない残り（後の単位と待ち）
    // を今のモードで引き直す（Vim の vgetorpeek は鍵ごとに今の State で表を引く・#1266）。
    // 返すのは最後に流した鍵の答え。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    delivered_units(const core::KeyMapEmit &emitted, std::span<const core::VimKey> typed);
    // 1 単位を流す。plain（表に無い鍵・`noremap` の右辺・左辺で始まる右辺のその分）はそのまま、
    // remapped（`map` の右辺の残り）は 1 鍵ごとに流す時点のモードで rhs_unit_step に 1 段だけ
    // 引かせて流す（#1276）。途中の鍵が失敗したら残りを捨て、その答えを返す。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    delivered_unit(std::span<const core::VimKey> plain, std::span<const core::VimKey> remapped);
    // 打った鍵の入口の 1 単位。表に当たった単位は右辺の鍵として（engine はマクロに積まない）流し、
    // 録画が単位の前に立っていれば打った左辺 lhs を右辺の最初の鍵の後で録画に積む。最初の鍵が
    // 録画を止めたら左辺も録らない（Vim の get_recorded が消すのは `q` を返した vgetc の間に録った
    // 鍵だけ・`nmap Z jq` は Z を残す・ADR 0176 の追補 32・33・#1312）。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    typed_unit(bool mapped, std::span<const core::VimKey> lhs, std::span<const core::VimKey> plain,
               std::span<const core::VimKey> remapped);
    // keys を順に deliver_vim_key へ流し、失敗した鍵で止めてその答えを返す。鍵を 1 つ流したら
    // 置いてある左辺を recorded_held_lhs で積む。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    delivered_keys(std::span<const core::VimKey> keys);
    // typed_unit が置いた左辺を、まだ録画が立っていれば録画に積んで消す（追補 32・#1312）。
    void recorded_held_lhs();
    // 読んでいない鍵の列 rest を引き直す。表を引けないモードの間は 1 鍵ずつそのまま流し、引ける
    // モードになったら最後の 1 鍵の前までを待ちに置いて打った鍵の入口で引く。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    typed_again(std::span<const core::VimKey> rest);
    // 次に読む鍵 front から表を引くモード。Vim モードで入力行が閉じていて、1 鍵の引数を待たず、
    // front が回数の続きの `0` でないときだけ値がある（core::vim_map_mode_of・#1311）。
    [[nodiscard]] std::optional<core::VimMapMode>
    key_map_mode(const core::VimKey &front) const noexcept;
    // 積んだ鍵を key_map_flush で流して空にする（MapTimeout と、待ちを保たない意図の入口）。
    void flush_key_map_pending();
    // 積んだ鍵を流さずに捨てる（窓が閉じていく EndSession だけ）。
    void discard_key_map_pending();
    // 入口で、意図を写す前に待ちの鍵を流すか捨て、Vim の先頭の判定を捨てる（#1374）。
    void settle_pending_keys(const EditorIntent &intent);
    [[nodiscard]] EditorDelivery timed(EditorDelivery delivered) const;
    // 待ちの合図（決定 4）。積んだ鍵が無ければ何も変えない（描き直さない）。
    void accept(const MapTimeout &);
    // 設定の `maps` と `mapleader` から表を作り直す。設定を置く 2 か所（起動・persist_settings）
    // だけが呼ぶ。作れない設定（読み手が拒むので届かない）は空の表。
    void refresh_key_map();
    // 再生の鍵の口（ADR 0048 の決定 8）。入力行が開いていれば窓と同じ入力行の intent へ、
    // 閉じていれば engine へ。失敗を返すのは engine の鍵だけ。
    [[nodiscard]] std::optional<core::VimRepeatFailure> deliver_vim_key(const core::VimKey &key);
    // 入力行が開いているときの 1 鍵の写し。写し漏れは std::visit / switch が落とす（CPP-002）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> command_key(const core::VimCharacter &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> command_key(core::VimSpecialKey key);
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    command_key(const core::VimSearchPattern &key);
    // 入力行の鍵の `<Up>` `<Down>`。履歴を動けなければ not_moved（Vim の beep_flush が先読みを
    // 捨てる・ex_getln.c・#1528）で、再生と :normal! の残りを打ち切る。
    [[nodiscard]] std::optional<core::VimRepeatFailure> recalled_key(core::CommandEdit direction);
    // 入力行の種類で読み替える編集（#1550・#1643・#2192）。Vim の行でない入力の Vim の行だけの
    // 編集は捨て、Vim の `/` `?` の Tab は文字の Tab として入れ、`Ctrl-R` は名前の待ちを立て、
    // 待ちの間の編集はレジスタの名前の側（register_key）へ渡す。読み替えたら真。
    [[nodiscard]] bool rerouted_edit(const EditCommand &intent);
    // `Ctrl-R` の後の 1 鍵（Vim の c_CTRL-R・#2192）。名前の鍵はレジスタ、`Ctrl-W` `Ctrl-A` は
    // キャレットの語を差し込み、ほかの鍵は何もしない（鍵の無い編集は値なし）。語が無ければ E348 で
    // refused（再生の残りを打ち切る）。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    register_key(const std::optional<core::VimKey> &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> cursor_text_pasted(core::VimSpecialKey key);
    void register_pasted(char32_t name);
    // 入力行へ文字列を差し込む（打った文字と `Ctrl-R` の本文の 1 本・録画はしない）。
    void inserted_command_text(std::string_view utf8);
    // 1 鍵を engine へ流して効果を写す唯一の経路（ADR 0030 の決定 7）。打った鍵も再生の鍵も
    // ここを通り、鍵が閉じた失敗で終わったら理由を返す（ADR 0046 の決定 3）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> step_vim(const core::VimKey &key);
    // engine の 1 歩（鍵の vim_step か `:N` の vim_line_jumped）を測って写す 1 本。
    // 要求の往復・マーク・効果・キャレットの寄せは鍵と同じ（Issue #847）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> stepped_vim(const VimStepSource &source);
    // INSERT の `Ctrl-o` の始め直し（ADR 0182 の決定 2・8）。engine を呼ぶのは restart_vim_insert
    // の 1 本で、鍵の後（due）と engine の外の命令の後（入力行・クリック）の 2
    // つの合図がそこを通る。
    void restart_due_vim_insert(core::Offset command_caret);
    void resume_vim_insert();
    void restart_vim_insert(core::Offset command_caret);
    // stepped_vim が測った 1 歩を状態へ写す（寄せと先頭の判定の前まで）。step.next は状態へ移す
    // ので、呼んだ後は読まない（鍵の後のモードは呼ぶ前に控える・#2305）。
    void applied_vim_step(core::VimStep &step, core::VimMode before);
    [[nodiscard]] std::expected<core::VimStep, TextLayoutFailure>
    measured_vim_step(const VimStepSource &source);
    // engine の要求（表示領域・行の画面行数・行の中の画面行）に 1 つ応えて view へ置く（ADR 0129 の
    // 決定 2・ADR 0144 の決定 2）。
    [[nodiscard]] std::expected<void, TextLayoutFailure>
    answered_vim_request(const core::VimStep &step, core::VimEditorView &view,
                         std::vector<core::VimLineRows> &rows,
                         std::vector<core::VimRowSpan> &spans);
    void load_vim_clipboard(const core::VimKey &key);
    // OS の本文を読んで写しを置く（unnamed なら無名へ・ほかは `"+` の写しへ・ADR 0051 の決定 3）。
    void place_vim_clipboard(bool unnamed);
    // `:pu +` `:pu *` は流す直前に OS の本文の写しを置く（`"+p` と同じ・#2193）。
    void place_put_clipboard(const VimStepSource &source);
    // `:r {file}`（#2320）。読んで engine の 1 歩へ渡す。断りは再生を打ち切る失敗。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    read_lines_from(const core::ExReadRequest &request);
    void send_vim_clipboard(const std::optional<core::VimRegister> &written);
    // 再生のあいだに積んだ編集を 1 つの undo 単位に畳む（ADR 0046 の決定 3）。
    void merge_replayed_edits(const core::EditHistory &before, const core::TextBuffer &text);
    // 再生の中でアクティブな文書が替わるとき（ADR 0057 の決定 3）。出ていく文書に積んだ編集を
    // その文書の 1 単位に畳み、入った文書の今の履歴と本文を次の畳みの起点にする。undo の単位は
    // 文書ごとで、再生の外では何もしない。
    void close_replayed_unit();
    void reopen_replayed_unit();
    // 再生の最初の周を列の先頭へ差し込み、残りの周を replay_rounds_ に置く（#1341）。深さが
    // 上限を超えたら何も差し込まず残りを捨てる（決定 4）。
    void queue_replay(const core::VimReplay &effect, std::size_t depth);
    // 1 周ぶんの鍵を列の先頭へ差し込む。more なら最後の鍵に round_end を立てる。
    void queued_round(std::span<const core::VimKey> keys, ReplayLevel level, bool more);
    // round_end の鍵を取り出したとき、replay_rounds_ の頂の次の周を積む。
    void next_replay_round();
    // 鍵の失敗と深さの上限で、列・周・待ちを全部捨てる。
    void dropped_replay();
    // 再生の列から次の 1 歩を流してよいか（#1351・施主決定 D75）。いちばん外の再生で流した歩が
    // core::vim_replay_key_limit に達していたら、列・周・待ちを捨てて 1 行知らせ、偽を返す。
    [[nodiscard]] bool replay_step_allowed();
    // 再生の列を先頭から流す 2 本（#1312）。表が空なら plain（今までの道のまま・鍵ごとの分岐と
    // 割り当てを足さない）、表に行があれば mapped（`@` の鍵は流す時点の表で引く・`.` の鍵は
    // 引かない）。どちらも失敗した鍵で列の残りを捨てる。
    void replayed_plain_queue();
    void replayed_mapped_queue();
    // mapped の列の先頭の 1 鍵。macro の鍵は replayed_macro_key、repeat の鍵はそのまま流す
    // （待ちがあれば先に流す）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> replayed_front();
    // `@` の 1 鍵を打った鍵の入口と同じ key_map_step で引く。待ちは再生の中だけで持つ
    // replay_pending_ に積み、state_ の待ち（打った鍵の分）とは混ぜない。
    [[nodiscard]] std::optional<core::VimRepeatFailure> replayed_macro_key(const core::VimKey &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> replayed_step(core::KeyMapPass pass,
                                                                      const core::VimKey &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> replayed_step(core::KeyMapPending pending,
                                                                      const core::VimKey &key);
    [[nodiscard]] std::optional<core::VimRepeatFailure> replayed_step(core::KeyMapEmit emitted,
                                                                      const core::VimKey &key);
    // 引いた答えの最初の単位だけを流す。読んでいない残り（後の単位と待ち）は先に列の先頭へ戻す
    // ので、単位の中の `@` の鍵はその前に入り（Vim は typebuf の先頭へ差し込む）、残りは単位の
    // 後のモードで引き直される（追補 23 の写し）。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    replayed_unit(const core::KeyMapEmit &emitted, std::span<const core::VimKey> typed);
    // 列が尽きたときと `.` の鍵の前に、再生の待ちを key_map_flush で流す（タイマーは使わない）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> flushed_replay();
    // keys を今の深さと kind で再生の列の先頭へ戻す。
    void requeued(std::span<const core::VimKey> keys, core::VimReplayKind kind);
    void accept(const RefreshAppearance &);
    // 開く道の 1 本（ADR 0056 の決定 5・ADR 0060 の決定 7・ADR 0159 の決定
    // 1・3〜5）。同じファイルの タブへ切り替える → 読みの port に頼む。同期に揃えば adopt_read
    // で続け、裏へ回れば読み込み中の 要求を置いて戻る。同じファイルを読み込み中なら 2
    // 本目を頼まない。ほかの読み込み中の要求は 取り消す。開けなければタブを足さず、reply
    // の告げ方で告げる。開けたら opened_as の開き方で開く（ADR 0179 の決定 3）。
    void open_document(const core::FilePath &path, OpenFailureReply reply, OpenedAs opened_as);
    // 読みの結果を受ける 1 本（決定 3・5）。読み込み中の要求の券のものだけを使う。進み具合は要求に
    // 置き、終わりは採る瞬間まで留める（追補 2）。採るのは settle_reads。
    void adopt_read(DocumentReadOutcome outcome);
    void adopt_progress(const DocumentReadProgress &progress);
    void adopt_finished(DocumentReadFinished finished);
    [[nodiscard]] std::optional<DocumentReadFinished> take_arrived(std::uint64_t ticket);
    // 歩き・入力行・面・IME の変換中・Vim の待ち・map の待ちの最中か（揃った結果とごみ箱の結果を
    // 採らない・追補 2・5・#1014 の 2 回目のレビュー m-A）。留める条件の 1 本。
    [[nodiscard]] bool reads_held() const noexcept;
    // reads_held のうち入力行を除く側（Ctrl+Tab の歩き・本文の IME の変換・Vim の待ち）。Vim の
    // 待ちは vim_waits_for_key の 1 本で見る（#2241）。整形の当てない条件も読む。
    [[nodiscard]] bool user_midway() const noexcept;
    // 留めた結果を頼んだ順に採る（追補 2・4）。開く要求は open_read か answer_unopened へ、タブの
    // 読みは finish_tab_read へ渡す。
    void settle_reads();
    [[nodiscard]] bool settle_read(std::uint64_t ticket, bool open_waiting);
    void finish_reading(const core::FilePath &path, OpenRequest request,
                        std::expected<OpenedDocument, FileFailure> document);
    void finish_reading(const core::FilePath &path, AutosaveId tab,
                        std::expected<OpenedDocument, FileFailure> document);
    void finish_tab_read(AutosaveId tab, std::expected<OpenedDocument, FileFailure> document);
    [[nodiscard]] std::optional<std::size_t> tab_position_of(AutosaveId tab) const;
    // 揃った文書を開く（決定 4）。待っている間に同じファイルのタブができていればそこへ切り替え、
    // 何も書いていない無題ならそこに開き、ほかは新しいタブを足す。transient で開くときは、
    // プレビューのタブがあれば置き換え、無ければ開いたタブに印を付ける（ADR 0179 の決定 3）。
    void open_read(const core::FilePath &path, OpenedDocument opened, OpenedAs opened_as);
    // 開いた本文を何も書いていない無題に置くか、アクティブの右に新しいタブを足して置く（決定 5 の
    // (b)(c)）。open_read と言語サーバーの記録の写しが同じ 1 本を通る。
    void place_opened(core::TextBuffer text, Document document);
    // 既に開いているタブ position へ切り替える（決定 3-1）。pinned ならそのタブの印を消す
    // （決定 3 の pinned・4-3・4-5）。transient なら印は変えない。
    void reach_open_tab(std::size_t position, OpenedAs opened_as);
    // 開く道が着地したタブ landed が、まだ 1 度も書いていない文書なら、外で出来たファイルを読む
    // （未変更のとき）か 1 行知らせる（打った後）。無いままなら何もしない（ADR 0056 の 2026-12-28
    // の 追補の決定 10）。ただの切り替えはここを通らず、ファイルに触れない。
    void settle_unwritten_landing(AutosaveId landed);
    // 着地で読んだ本文を読み直しの 1 本 reload_from で当てる。空のファイルなら知らせない。
    void adopt_landing(OpenedDocument opened);
    // 木の `a` で作った 0 バイトのファイルと同じ名前の、まだ書いていない文書を、作ったファイルに
    // 合わせる（同じ追補の決定 11）。
    void agree_created_file(const core::FilePath &path);
    // 同じファイルを読み込み中の開く要求があれば、pinned の要求でその開き方を pinned に改める
    // （揃ったときにプレビューのタブにしない・決定 4-3）。あれば真。
    [[nodiscard]] bool joined_reading(const core::FilePath &path, OpenedAs opened_as);
    // path を読み込み中の開く要求があるか。
    [[nodiscard]] bool opening(const core::FilePath &path) const;
    // 開いたアクティブなタブに、transient なら印を付ける（決定 3-3）。
    void mark_opened(OpenedAs opened_as);
    // アクティブなタブがプレビューのタブなら印を消す（決定 4-2 の保存の成功）。
    void pin_active_tab();
    // 開けなかったことを呼び手ごとの今の規則で告げる（ADR 0060 の決定 7・ADR 0159 の決定 6）。
    void answer_unopened(const core::FilePath &path, FileFailure failure, OpenFailureReply reply);
    // 無いファイルの名前で空の文書を開けるか（ADR 0056 の 2026-12-28 の追補・#2251）。名前が
    // core::entry_name_problem を通り、親のフォルダが在ること。
    [[nodiscard]] bool names_new_document(const core::FilePath &path) const;
    // まだ 1 度も書いていない空の文書を path の名前で開き、Vim の `"名前" [New]` を知らせる。
    // ファイルは作らない（最初の保存で出来る）。
    void open_unwritten(const core::FilePath &path);
    // 読み込み中の要求を取り消す（券の仕事をやめさせて要求と留めた結果を消す・決定 5）。
    // only_opens なら開く要求だけ、そうでなければタブの読みも。
    void cancel_readings(bool only_opens);
    // 揃う前に閉じたタブの読みを取り消す（追補 1）。
    void cancel_closed_tab_reads();
    // apply の終わりの後始末（閉じたタブの読みの取消と、留めた結果の採用・追補 1・2）。
    void follow_reads();
    // WorkCompleted の道で読みの結果を全部引いて採る（決定 9）。
    void collect_reads();
    // 読み込み中の 1 行（決定 4）。「読み込み中: <題名> 37%」。要求が無ければ値なし。
    [[nodiscard]] std::optional<core::DisplayText> reading_message() const;
    void accept(const OpenDocument &intent);
    // 一覧から選んだファイルを開く。失敗は 1 行の知らせで、not_found で出どころが履歴の候補の
    // ときだけ履歴から外す（ADR 0062 の決定 18）。
    // opened_as はエクスプローラーの面のクリック 1 回だけが transient（ADR 0179 の決定 3）。
    void open_listed(const core::FilePath &path, std::optional<core::PaletteOrigin> origin,
                     OpenedAs opened_as);
    // 閉じたファイルを履歴に記録する（read → history_recorded を順に → write）。空なら何もしない。
    void remember(const std::vector<core::FilePath> &paths);
    void forget(const core::FilePath &path);
    void accept(const SaveDocument &intent);
    // アクティブな文書をファイルから読み直す（ADR 0202 の決定 5）。
    void accept(const ReloadDocument &intent);
    void accept(const AdjustFontSize &intent);
    void accept(const CommandText &intent);
    void accept(const EditCommand &intent);
    void accept(const ScrollPaletteList &intent);
    // 面と `:` の補完の面の見えている行数を窓の寸法に合わせる 1 か所（ADR 0150 の決定 1）。
    // 意図と鍵を写した後に呼ぶ。行数が同じなら何もしない。
    void fit_command_rows();
    void accept(const SubmitCommand &);
    void accept(const CancelCommand &);
    void accept(const PasteCommand &);
    // Ctrl+P（ADR 0060 の決定 6）。候補の列を入力が空で開き、先頭を選ぶ。
    void accept(const OpenCommandPalette &);
    // 開いているタブの一覧（「∨」と `:tabs`・ADR 0060 の決定 6）。Ctrl+P と同じ列を入力 `#` で
    // 開き、アクティブなタブの行を選ぶ。
    void accept(const OpenTabList &);
    // 操作の一覧（F1・ADR 0078 の決定 9）。`:ls` と同じ口で入力 `?` の面を開く。入力行や面が
    // 開いていれば、取り消してから `?` の面に置き換える。
    void accept(const OpenOperationList &);
    // プロジェクトの全文検索（ADR 0167 の決定 1・Ctrl+Shift+F）。`:grep` と同じ口で入力 `!` の面を
    // 開く。入力行や面が開いていれば、取り消してから置き換える。
    void accept(const OpenProjectSearch &);
    // プレビュー欄の置き方を次へ（ADR 0189 の決定 3・EditorControllerFinderPreview.cpp）。設定の
    // 1 本 persist_settings で書く（変わったときだけ）。
    void accept(const CycleFinderPreview &);
    // ---- 探して見る面のプレビュー欄（ADR 0189・EditorControllerFinderPreview.cpp）
    // 面で選んでいる候補の表示値（決定 4）。欄を持たない出どころ・候補が無いときは値なし。段 P1 は
    // 開いているタブの文書だけ手元の本文から窓を作り、ほかは見出しと 1 行の知らせ。
    [[nodiscard]] std::optional<PreviewSnippet>
    preview_snippet(const core::CommandPalette &palette) const;
    // 帯の位置 position の文書の本文と言語（アクティブ・読み込み済みの脇の束）。まだ読んでいない
    // 文書と範囲の外は値なしで、読まない（reach_tab を呼ばない・決定 4）。
    [[nodiscard]] std::optional<std::pair<const core::TextBuffer *, core::Language>>
    tab_text_at(std::size_t position) const;
    // 候補が指すファイル（パスの無い候補は無し）と、それを開いているタブの帯の位置。
    [[nodiscard]] std::pair<std::optional<core::FilePath>, std::optional<std::size_t>>
    preview_target(const core::CommandChoice &choice) const;
    [[nodiscard]] std::pair<std::optional<core::FilePath>, std::optional<std::size_t>>
    diagnostic_preview_target(const core::CommandChoice &choice) const;
    // 全文検索の当たりの候補なら窓の中心（ほかは無し）。
    [[nodiscard]] std::optional<PreviewAnchor>
    preview_anchor_of(const core::CommandPalette &palette, const core::CommandChoice &choice) const;
    // 選んでいる候補が port で読む窓を要るならその要求（券は 0・段 P2）。
    [[nodiscard]] std::optional<PreviewRequest>
    preview_request_of(const core::CommandPalette &palette) const;
    void held_preview(const PreviewKey &key, PreviewSnippet &snippet) const;
    // 意図の出口で要求と取消を決める 1 本と、WorkCompleted の collect の 1 本（決定 4）。
    void settle_finder_preview();
    void collect_finder_preview();
    void forget_finder_previews();
    // ---- 全文検索（ADR 0167・EditorControllerProjectSearch.cpp）
    // 意図の出口と面を開く道の 1 本（決定 1）。面が `!` の出どころで検索語が前と違えば、前の券を
    // 取り消し、前の当たりを面から外し、新しい券で頼む（検索語が空・解析できない・探す場所が無い
    // なら頼まずに状態の 1 行だけ）。面が閉じた・ほかの出どころへ移ったら取り消して控えを消す。
    void settle_project_search();
    void start_project_search(std::string_view query);
    // 今の券の要求がまだ終わっていなければ cancel する。
    void cancel_project_search();
    // 探す場所（決定 2）。設定のルート、無ければアクティブな文書のフォルダ、無題なら値なし。
    [[nodiscard]] std::optional<core::FilePath> project_search_root() const;
    // WorkCompleted の 1 本（決定 4）。今の券の batch の当たりを面の後ろへ足し、進み具合を写す。
    void collect_project_search();
    void adopt_project_batch(const ProjectSearchBatch &batch,
                             std::vector<core::CommandChoice> &more);
    // 面の当たりの index 番目を開く（決定 5・open_listed の 1 本）。
    void open_project_hit(std::size_t index);
    // 開いた当たりの文書がアクティブならキャレットを置く（`''` を置いてから
    // PlaceCaret）。開く要求が 消えていれば（開けなかった）置く先を捨てる。
    void land_project_hit();
    // 飛ぶ前の位置を `''` とジャンプの列に置く 1 本（全文検索の当たり・定義・診断の跳び）。
    void set_context_mark();
    // 着地の位置 → アクティブな本文の行と桁（選択肢ごとの写し先を std::visit で引く・言語
    // サーバーの Position は lsp_offset_of の 1 本）。
    [[nodiscard]] core::TextPosition landed_position(const LandingPlace &place) const;
    [[nodiscard]] core::TextPosition landed_position(const core::TextPosition &position) const;
    [[nodiscard]] core::TextPosition landed_position(const LspLanding &landing) const;
    // 進み具合の表示値（面が `!` の出どころのときだけ）。
    [[nodiscard]] std::optional<ProjectSearchView> project_search_view() const;
    // 見えている当たりの行の表示値（面が `!` の出どころのときだけ・rows と同じ窓）。
    [[nodiscard]] std::vector<core::ProjectHitRow> project_hit_rows(std::size_t first,
                                                                    std::size_t count) const;
    // 面を開く 2 つの意図の 1 本。前の面の残りを collect で捨て、券を進め、同じフォルダを頼む
    // （ADR 0062 の決定 14）。input と selected は CommandPalette::opened へ渡す。
    void open_palette(std::string_view input, std::size_t selected);
    // アクティブな文書のフォルダを頼む。無題とフォルダを取り出せないパスでは頼まない。
    void request_folder(const std::vector<core::CommandChoice> &entries);
    // folder にある、一覧にもう出ているファイル（開いているタブと履歴の候補 entries）。
    [[nodiscard]] std::vector<core::FilePath>
    listed_in_folder(const core::FilePath &folder,
                     const std::vector<core::CommandChoice> &entries) const;
    // path が folder の直下にあるか（ファイルのあるフォルダと folder を FilePort の規則で比べる）。
    [[nodiscard]] bool in_folder(const core::FilePath &path, const core::FilePath &folder) const;
    // 届いたファイルを同じフォルダの候補にする（出さない拡張子と一覧にもう出ているものを除く・
    // OS が返した順のまま）。
    void append_folder_choices(const std::vector<core::FilePath> &files,
                               std::vector<core::CommandChoice> &choices) const;
    // Ctrl+P の面の候補の列を作る 1 本（ADR 0060 の決定 6）。登録順のフォルダのブックマーク
    // （ADR 0198 の決定 2）→ 開いているタブ（帯の順）→ 履歴（新しい順・タブと登録を除く）。タブの
    // 直後へ登録順のブックマークを合流する（ADR 0063）。
    [[nodiscard]] std::vector<core::CommandChoice>
    palette_entries(const FileBookmarks &bookmarks, const FolderBookmarks &folders) const;
    [[nodiscard]] std::vector<core::CommandChoice>
    palette_tabs(const FileBookmarks &bookmarks) const;
    void append_bookmark_choices(const FileBookmarks &bookmarks,
                                 std::vector<core::CommandChoice> &entries) const;
    // フォルダの候補（出どころ folder_bookmark・選ぶと root を切り替える land・同じフォルダの重複は
    // 1 つ）。有るかは見ない（選んだときの 1 回だけ・ADR 0198 の決定 5）。
    void append_folder_bookmark_choices(const FolderBookmarks &folders,
                                        std::vector<core::CommandChoice> &entries) const;
    void accept(const ToggleBookmark &);
    // 今の root のフォルダの付け外し（ADR 0198 の決定 3）。root が空なら 1 行知らせる。
    void accept(const ToggleRootBookmark &);
    // 窓の位置と大きさを覚えるかの反転（ADR 0199 の決定 10）。`:set restorewindow!` と同じ 1 本。
    void accept(const ToggleRestoreWindow &);
    // Zen の出入り（ADR 0208 の決定 2・3）。入るときに木に焦点があれば本文へ移す。
    void accept(const ToggleZen &);
    // Zen の間の Esc を意図の入口で数える（決定 7）。2 回目で operation_request に toggle_zen。
    void note_zen_escape(const EditorIntent &intent);
    // 数える Esc か（受ける前の状態で決める・決定 7）。
    [[nodiscard]] bool quiet_escape(const EditorIntent &intent) const;
    // Zen の下の 1 行の字数（決定 7）。Zen でなければ数えず値なし。文書か改訂番号が変わったとき
    // だけ数え直し、ほかは覚えた値。
    [[nodiscard]] std::optional<std::size_t> zen_characters();
    // 「覚えるか」を置いて window.v1 をその場で書く（読む → restore を変える → 書く・決定 3）。
    // 書けなければ 1 行知らせる（settings_unsaved）。
    void set_restore_window(bool restore);
    // window.v1 を読む 1 本（起動の構築と、閉じるとき・切り替えのときの読み直し・決定 1 と
    // 2026-12-06 の追補）。読めれば持つ値を替え、読めなければ持つ値のまま。持つ値を返す。
    [[nodiscard]] WindowMemory reread_window_memory();
    // 持つ値を替えて window.v1 へ書く。書けなければ 1 行知らせる（settings_unsaved）。
    void write_window_memory(const WindowMemory &memory);
    // 窓が閉じるときの記録（決定 1・3・7）。覚えるなら読み直した restore を保って記録を書き、
    // 覚えないなら書かない。書けなくても何も出さない。
    void remember_window(const std::optional<core::WindowPlacement> &placement);
    // 付け外しの読み → 付け外し → 書きの 1 本（ファイルは bookmarks.v1、フォルダは folders.v1）。
    void toggle_file_bookmark(const core::FilePath &path);
    void toggle_folder_bookmark(const core::FilePath &folder);
    // `*` のフォルダの候補を選ぶ（ADR 0198 の決定 4・5）。無ければ切り替えずに 1 行・登録は残す。
    // 有れば set_explorer_root の 1 本。
    void choose_folder_bookmark(const core::CommandChoice &choice);
    [[nodiscard]] std::optional<BookmarkTarget> bookmark_target() const;
    [[nodiscard]] bool bookmark_toggle_allowed() const;
    void accept(const ActivateCommandChoice &intent);
    void accept(const SearchHop &intent);
    void accept(const StoreVimRegister &intent);
    // 通常モードの検索・置換・行へ移動（ADR 0174）。Vim モードは入力行の前置き（決定 2）。
    void accept(const BeginFind &);
    void accept(const BeginGoToLine &);
    void accept(const BeginReplace &);
    // Vim モードで一覧から選んだ操作の鍵を 1 つ engine へ流す（`/` `:` `n` `N`・
    // 決定 2）。INSERT なら先に <Esc> で NORMAL へ戻す（INSERT の `/` は文字）。
    std::optional<core::VimRepeatFailure> step_vim_command(core::VimKey key);
    // 「検索: 」の確定と F3 / Shift+F3（決定 3・6）。語 typed（打ったまま）を逃がして engine の
    // 検索の鍵 1 つにし、入力行は閉じない。confirmed は Enter（断りの音を鳴らす）。
    std::optional<core::VimRepeatFailure>
    hop_find(std::string_view typed, core::VimSearchDirection relative, bool confirmed);
    // Ctrl+F（phase は find）と Ctrl+H（replace_with）の「検索: 」を前回の語で開く（決定 3）。
    void open_find(FindPhase phase);
    // 置換の流れの「検索: 」の Enter（決定 3・7）。今の当たりへ移ってから「置換後: 」を開く。
    // 見つからなければ「検索: 」のまま E486。
    std::optional<core::VimRepeatFailure> advance_to_replacement(const core::SearchLine &line);
    // 「置換後: 」の Enter（決定 7）。今の当たりを 1 件置き換える Edit 1 回 → 次の当たりへ。
    std::optional<core::VimRepeatFailure> replace_current(const core::SearchLine &line);
    // 「置換後: 」の Ctrl+Enter（決定 7）。core の substituted_all の Edit 1 回。ほかの入力行では
    // 何もしない。
    void replace_all_matches();
    // 置換の語 FindState.pattern を逃がして今の大小の旗で解いた照合器。空・解けなければ値なし。
    [[nodiscard]] std::optional<core::VimPattern> find_pattern() const;
    // 次の検索の起点を at の直前の文字に置く（at から始まる当たりを飛ばさない・決定 7）。置換の
    // Edit の後はキャレット、「置換後: 」へ進むときは今の当たりの始まり。
    void restart_find_before(core::Offset at);
    // 入力行の無い F3 / Shift+F3 と一覧の「次を検索」「前を検索」（決定 2・6）。本文の順の向きを
    // 最後の検索の向きと比べて `n` か `N` を流す。
    void repeat_find(core::VimSearchDirection relative);
    // 「行: 」の確定（決定 8）。`:N` と同じ着地へ行き、桁があれば行の中へ寄せる。
    void go_to_line(const core::SearchLine &line);
    // タブ（ADR 0056 の決定 3・4・6）。切り替えは leave_document → EditorState の置く・広げる →
    // enter_document の順で、どの意図もこの 1 本を通る。
    void accept(const NewTab &);
    void accept(const SwitchTab &intent);
    // 帯のタブのドラッグ（ADR 0056 の 2026-12-22 の追補）。`:tabmove` と同じ with_tab_moved の 1
    // 本。
    void accept(const DragTab &intent);
    // 使った順の歩きと確定（ADR 0058 の決定 3）。歩きの 1 歩も上の切り替えと同じ 1 本を通る。
    void accept(const WalkRecentTab &intent);
    void accept(const SettleRecentTab &);
    void accept(const CloseTab &intent);
    // 題名のダブルクリック（ADR 0179 の決定 4-4）。そのタブへ切り替え、切り替えが成ったタブが
    // プレビューのタブなら印を消す（通し番号で比べる・#1427 の L1）。
    void accept(const PinTab &intent);
    // 窓が閉じていくときに前回のタブの一覧を書く（ADR 0059 の決定 3）。状態は変えない。
    void accept(const EndSession &intent);
    // 裏の仕事の合図（ADR 0062 の決定 7）。使う人の操作の途中の状態を動かさない。
    void accept(const WorkCompleted &);
    // エクスプローラー（ADR 0162 の決定 3〜7・EditorControllerExplorer.cpp）。4 つの意図と
    // ルートの選びの答えはどれも使う人の操作（歩きを確定し、知らせを消す）。
    void accept(const ToggleExplorer &);
    void accept(const ExplorerKey &intent);
    void accept(const PointExplorer &intent);
    void accept(const ScrollExplorer &intent);
    void accept(const ExplorerRootChosen &intent);
    void accept(const ResizeExplorer &intent);
    void accept(const ResizeSplit &intent);
    void accept(const ResizePane &intent);
    // マウスを載せた面の行（#1390）。使う人の操作ではない（帯の PointTitleBar と同じ側）。
    void accept(const HoverExplorer &intent);
    // 読み直し（#2226 の段 1）。窓が前面に戻った合図（使う人の操作ではない）と、手の操作
    // 「エクスプローラーを読み直す」（面の R
    // と同じ・使う人の操作）。どちらも開いていて読み込み済みの
    // フォルダを、届いていないものに重ねずに頼む（refresh_explorer）。
    void accept(const WindowActivated &);
    void accept(const RefreshExplorer &);
    // by_hand は使う人が頼んだ読み直し（操作と面の R）。前の読みが失敗したフォルダも読み、また
    // 失敗したら 1 行知らせる。合図と保存と面の出し直しは前の読みが失敗したフォルダを頼まず、
    // 読み直しの失敗を知らせない（設計席の裁定 m1）。
    void refresh_explorer(bool by_hand);
    [[nodiscard]] bool mark_explorer_node(std::size_t node, bool by_hand);
    // 面を消している間に新しいファイルを保存したら、面を出したときに 1 回読み直す（裁定 m2）。
    [[nodiscard]] bool explorer_stale_on_show(const Document &document,
                                              const SaveDocument &intent) const;
    [[nodiscard]] bool saves_new_file(const Document &document, const SaveDocument &intent) const;
    // 書けた後の木の読み直し（folder と stale は書く前に決めた値・見ているタブも脇のタブも同じ）。
    void follow_new_file(const std::optional<core::FilePath> &folder, bool stale);
    void refresh_explorer_on_show();
    // 読みの失敗（裁定 m1）。初めての読みは子の無い読み終えた扱いにして 1 行知らせ、読み直しは木を
    // 前のまま残して手の読み直しのときだけ知らせる。どちらも失敗したフォルダとして覚える。
    void fail_explorer_folder(const ExplorerFolder &pending);
    [[nodiscard]] bool explorer_failed(const core::FilePath &folder) const;
    // 手で頼んだフォルダの印を取り出す（控えから頼むときに 1 回）。
    [[nodiscard]] bool take_explorer_asked(const core::FilePath &folder);
    void requeue_stopped_explorer_folder();
    // 保存の前に、その保存でファイルが新しく出来るか名前が変わるとき（文書のパスと違う所へ書く・
    // 消されたファイルを書き直す）の親フォルダ。面が出ていて、そのフォルダが見えていて読み込み済み
    // のときだけ値（決め 2 の (a)）。上書き保存は値なし。
    [[nodiscard]] std::optional<core::FilePath>
    explorer_folder_saved_into(const Document &document, const SaveDocument &intent) const;
    [[nodiscard]] std::optional<core::FilePath>
    refreshable_explorer_folder(const core::FilePath &folder) const;
    // 書けた後に、そのフォルダ 1 つの読み直しを頼む（保存を待たせない・今読んでいても控える）。
    void refresh_explorer_folder(const core::FilePath &folder);
    // 読み直しを頼むフォルダを控えに足す。足せたら真。in_flight は今 port が読んでいるフォルダも
    // 足すか（保存の後は、書く前に走った読みを読み直す）。
    bool mark_explorer_stale(const core::FilePath &folder, bool in_flight, bool by_hand);
    // 開いていて読み込み済みで、祖先がどれも開いている（見えている）フォルダの節か。
    [[nodiscard]] bool explorer_refreshable(std::size_t node) const;
    // 次に頼むフォルダ。開いたまま読んでいないフォルダ（木の節の順）が先で、無ければ読み直しの控えの
    // 先頭（もう見えていない・読み込み済みでないものは捨てる）。Ctrl+P の面に止められた読み直しは
    // 控えの先頭へ戻す。
    [[nodiscard]] std::optional<core::FilePath> next_explorer_folder();
    [[nodiscard]] std::vector<core::FilePath> unsaved_files() const;
    [[nodiscard]] ExplorerRowView explorer_row_view(const core::ExplorerRow &row,
                                                    std::span<const core::FilePath> unsaved) const;
    // `:set root=.` の要求（決定 7）。
    void run_root_request(core::ExRootRequest request);
    // 設定 root へ書いて「root=<path>」を知らせる。書けなければ失敗の 1 行。
    void set_explorer_root(const core::FilePath &folder);
    void focus_explorer(bool focused);
    // 面の行数（決定 2・E4 の追補）。行の高さは本文と同じで、先頭の 1 行はルート名なので本文の
    // 見えている行数 − 1（最小 1）。
    [[nodiscard]] std::size_t explorer_page() const noexcept;
    void step_explorer(bool down);
    void select_explorer_row(std::size_t row);
    void release_explorer(const std::optional<core::FilePath> &released, std::size_t row);
    // 1 回のクリック（opened_as は transient）と、1 打目が効かなかった 2 打目（pinned）の 1 本。
    void click_explorer_row(std::size_t row, OpenedAs opened_as);
    void double_click_explorer(std::size_t row);
    void second_click_explorer(const core::FilePath &path);
    void open_explorer_folder(std::optional<std::size_t> row);
    void enter_explorer_row(std::optional<std::size_t> row);
    void collapse_explorer_row();
    // 面の鍵の段 1（#2119・ADR 0162 の 2026-12-07 の追補）。本体は
    // EditorControllerExplorerKeys.cpp。 g の 2 打（g_pending）・先頭か末尾（last）・1
    // 画面（down）・`/` `?` の入力行を開く・`n` `N` （reverse は
    // N）・入力行の確定・打っている間の当たり（update_search_preview の 1 か所から）・
    // 取消の戻し（cancel_command_input の 1 か所から）。
    [[nodiscard]] bool take_explorer_g();
    void press_explorer_g(bool pending);
    void jump_explorer_edge(bool last);
    void page_explorer(bool down);
    void open_explorer_search(core::VimSearchDirection direction);
    void repeat_explorer_search(bool reverse);
    [[nodiscard]] bool found_explorer_row(const std::string &pattern,
                                          core::VimSearchDirection direction);
    void submit_explorer_search(const core::SearchLine &line);
    void preview_explorer_search();
    void restore_explorer_origin();
    // 設定が変わった後（persist_settings）と起動の 1 か所。木をルートに揃え、読むものを頼む。
    void sync_explorer();
    // ミニマップ（ADR 0171 の決定 1 と追補）。設定が変わった後（persist_settings）と起動の 1 か所
    // だけが sync_minimap で minimap_shown_ を置く。編集の 3 か所（replace・undo・redo）の
    // note_minimap_edit と frame の 1 か所の add_minimap は、オフなら最初の 1 行で返る
    // （forget_syntax_before・explorer_view と同じ早い return）。本体は
    // EditorControllerMinimap.cpp。
    void sync_minimap();
    void note_minimap_edit(const core::TextBuffer &after, const core::Edit &edit);
    void add_minimap(EditorFrame &result);
    // 面の上の押しとドラッグ（決定 5 の追補）。本文の窓だけを送る（ScrollLines と同じ道）。
    void accept(const PointMinimap &intent);
    [[nodiscard]] bool grab_minimap(MinimapPointing pointing, AutosaveId tab);
    // FolderPort が今の誰かの仕事を走らせているか（エクスプローラーは 1 つずつ頼む）。
    [[nodiscard]] bool folder_busy() const noexcept;
    void request_explorer_folder();
    // FolderPort の collect の 1 本。エクスプローラーの分を木へ写し、全部を返す。
    [[nodiscard]] std::vector<FolderBatch> receive_folders();
    // 届いたフォルダの分のうち、開いている Ctrl+P
    // の面の今の券の分を候補に足す（accept(WorkCompleted)）。
    void append_palette_folders(const std::vector<FolderBatch> &batches);
    void adopt_explorer_batch(ExplorerFolder &pending, FolderBatch &batch);
    void place_explorer_entries(const core::FilePath &folder,
                                std::span<const core::ExplorerEntry> entries);
    // 表示形式（ADR 0140 の決定 2・3）。窓の問いの「はい」と Ex の `:set display=` が通る 1 本。
    void accept(const SelectDisplay &intent);
    // 言語（ADR 0154 の決定 4・5）。Ex の `:set filetype=` `:set ft=` が通る 1 本。
    void accept(const SelectLanguage &intent);
    void accept(const SelectSyntax &intent);
    // 保存の形（ADR 0010 の追補 #1049 の決定 1・2）。面・`:set fenc=` `:set ff=`・F1 の操作が通る 1
    // 本。
    void accept(const SelectDocumentFormat &intent);
    // 保存の形の候補の面（決定 2 の (a)・(c)）。候補は閉じた enum の全部で、今の値に印を付ける。
    void accept(const OpenDocumentFormatList &intent);
    // 表示言語の候補の面（ADR 0123 の追補 2026-11-13 の決定 8）。Ctrl+P の面を `:set language=` で
    // 開く。
    void accept(const OpenDisplayLanguageList &intent);
    [[nodiscard]] std::pair<std::vector<core::CommandChoice>, std::size_t>
    format_choices(core::DocumentFormatKind kind) const;
    // 枠（ADR 0148）。分ける・移る・閉じる・もう 1 つの枠を送る。
    void accept(const SplitPane &intent);
    void accept(const SwitchPane &);
    void accept(const ClosePane &);
    void accept(const ScrollPane &intent);
    // Markdown のプレビュー（ADR 0155）。見せ方の巡回は使う人の操作（決定 3・追補 #1354）、tick
    // は間引きの合図で使う人の操作ではない（決定 8）。
    void accept(const TogglePreview &);
    void accept(const PreviewTick &);
    // チェックボックスの切り替え（ADR 0155 の追補 24）。使う人の操作で、本文の編集 1 回。
    void accept(const TogglePreviewTask &intent);
    // 見せ方を選ぶ（ADR 0155 の改訂 16）。F1 の一覧と `:preview` の 1 本。
    void accept(const SetPreviewPlacement &intent);
    void place_preview(PreviewPlacement placement);
    // off から側の枠を開く（決定 3）。place_preview の side の 1 か所から呼ぶ。
    void open_side_preview();
    // 全面をやめて placement（off か side）へ。本文の見える位置を錨の行に揃える（改訂 17）。
    void leave_full_preview(PreviewPlacement placement);
    // `:preview?` と `:preview full|side|off` の答え（今の見せ方を 1 行）。
    void answer_preview(core::ExPreviewRequest request);
    // 全面の間の意図の振り分け（改訂 17）。入口の 1 か所で、写さずに受けたら真。
    [[nodiscard]] bool route_full_preview(const EditorIntent &intent);
    void run_full_preview_route(PreviewFullRoute route, const EditorIntent &intent);
    void finish_vim_g(const VimKeyPress &press);
    // 見せているプレビューの送りの量に lines（プレビューの行の単位）を足し、追従をやめる。畳むのは
    // ui（ADR 0155 の決定 7 の 2026-11-20 の追補・#1894）。追従中なら本文の先頭行の行頭から始める。
    void scroll_preview(std::int64_t lines);
    // 錨を本文の行 line の行頭へ置き直し、追従をやめる（`gg` `G` のような絶対の行き先・nudge と
    // pending は 0）。
    void anchor_preview_at(core::LineNumber line);
    // ui が畳んだ送り（#1894）。合図で、使う人の操作ではない（is_signal）。
    void accept(const PreviewScrollSettled &intent);
    // 全面で通常モードの Space（追補 25）。キャレットの行のタスクを切り替え、無ければ知らせる。
    void toggle_caret_task();
    // 全面の選択とコピー（改訂 18）。select_preview は preview_full_route が select と決めた意図
    // （Shift+矢印・マウス）だけを受け、Ctrl+A と Vim の `Ctrl-a` は select_all、Ctrl+C と Vim の
    // `y` は copy の行き先が select_all_preview と copy_preview_selection を呼ぶ。
    // PointPreview は全面でなければ何もしない。
    void accept(const PointPreview &intent);
    void select_preview(const EditorIntent &intent);
    void point_preview_selection(const PointPreview &intent);
    void move_preview_selection(core::CaretMotion motion);
    void select_all_preview();
    void copy_preview_selection();
    // プレビューが開いていれば、今の本文の解析を頼む（決定 3・6・9）。fresh は操作中の文書が
    // 替わったときで、前の結果と知らせを捨てて追従に戻す。16 MiB を超える本文は頼まず知らせる。
    void request_preview(bool fresh);
    // プレビューが開いていれば今の券の結果を引く（決定 6・10）。WorkCompleted の道だけが呼ぶ。
    void collect_preview();
    // プレビューが開いていれば、錨の要素から見える範囲の画像を錨に近い順に 1 つ頼む（ADR 0155 の追
    // 補 50・51）。口に頼み中があれば頼まない。解析の結果が届いたとき・画像の結果を引いたとき・
    // PreviewTick・錨を送ったときだけ呼ぶ。画像の節が無ければ何もしない。
    void request_preview_images();
    // プレビューが開いていれば画像の結果を引き、次の 1 つを頼む（追補 50）。WorkCompleted の道だけ
    // が呼ぶ。
    void collect_preview_images();
    // 画像の口の結果を全部引き、頼み中の券の結果があれば頼み中を解く（引く所はここの 1 本）。
    [[nodiscard]] std::vector<ImageOutcome> take_preview_images();
    // 本文が送られたら（前の frame と先頭行が違えば）プレビューを追従に戻す（決定 7）。frame の 1
    // か所。
    void follow_preview_on_scroll(core::LineNumber first_visible);
    // frame の入口のスクロールの読み（settled_scroll の後に follow_preview_on_scroll）。
    [[nodiscard]] ScrollState framed_scroll();
    // 2 枠で操作中の枠を閉じる（`:q` 系と `Ctrl-w c`・ADR 0148 の決定 5・ADR 0155 の決定 4）。
    void close_operated_pane();
    // 2 枠のときだけ close_operated_pane（`Ctrl-w q`・1 枠では何もしない）。
    void close_operated_pane_if_split();
    // `:close` と `Ctrl-w c` の 1 本。1 枠ではタブを閉じる頼みを立て、最後のタブなら
    // E444 で断る（D199・#2535）。
    void close_operated_pane_or_tab();
    // `Ctrl-w c`。上の 1 本の断りと頼みを、キーの失敗（再生の打ち切り）に読み替える。
    void close_by_window_key();
    // 操作中の枠の編集を、同じ文書を出しているもう 1 つの枠に写す（決定 9）。
    void adjust_other_by(const core::Edit &edit, const EditLines &lines,
                         const core::TextBuffer &after);
    // もう 1 つの枠が操作中の枠と同じ文書を見ているとき、写す 2 つの位置（キャレット・先頭行の
    // 行頭）。1 枠・別の文書では値なし（何も読まない）。
    [[nodiscard]] std::optional<std::pair<core::Offset, core::Offset>> other_spots() const;
    // 編集の始まりの行が覚えの行より前なら、その文書の構文の覚えを捨てる（ADR 0156 の追補 #827）。
    // 編集の 1 か所（replace・undo・redo）が本文を置く前に呼ぶ。
    void forget_syntax_before(const core::Edit &edit);
    // 開いた文書に格子表示を聞くかを、アクティブな文書ごとに 1 回だけ判定する（決定 2）。文書が
    // アクティブになった直後（開く・enter_document）と apply の終わりと起動の終わりから呼ぶ。
    // Ctrl+Tab で歩いている間は判定だけして聞かない（確定で聞く）。
    void ask_display();
    // 読み直した本文で格子表示の問いを判定し直す（ADR 0202 の追補 6・呼ぶのは reload_from だけ）。
    void rejudge_display(DisplayInquiryCause cause);
    // 表示形式を替え、窓の寸法が届いていれば先頭行を収めてキャレットを追う。
    void change_display(core::DisplayForm display);
    // 言語サーバー（ADR 0160 の決定 1・5〜7・9・追補）。本体は EditorControllerLanguageServer.cpp。
    // reconcile は apply と起動の終わりで、設定とアクティブな文書の言語から起きているべき子に
    // 合わせる（オフで子が居なければ分岐 1 つ）。tick は古さの合図で使う人の操作ではない。
    // 席（2026-11-20 の追補・段 S2）: serving はその言語の文書を受ける席、active_language_server
    // はアクティブな文書を受ける席のつながり（無ければ空）、holding はアクティブな文書を開いた席。
    // 席の鍵は（命令の行・root）で、同じ命令の行の言語は 1 席を共有する（2026-11-24 の追補・
    // #1952）。失敗の数と given_up は席の鍵（命令の行・root）ごと（trouble_of）。席が満ちたら
    // yield が最も前に使った席を譲らせる。
    void reconcile_language_server();
    [[nodiscard]] std::optional<LanguageServerSlot> serving_slot(core::Language language) const;
    [[nodiscard]] const LanguageServerLink &active_language_server() const;
    [[nodiscard]] std::optional<LanguageServerSlot> holding_slot() const;
    [[nodiscard]] std::optional<LanguageServerSlot> holding_slot(AutosaveId tab) const;
    [[nodiscard]] std::optional<LanguageServerSlot> free_slot() const;
    [[nodiscard]] LanguageServerLink &link_of(LanguageServerSlot slot);
    [[nodiscard]] LanguageServerTrouble &trouble_of(std::string_view command,
                                                    const std::optional<core::FilePath> &root);
    [[nodiscard]] bool seat_given_up(std::string_view command, const core::FilePath &root) const;
    [[nodiscard]] bool language_server_given_up(core::Language language) const;
    // 設定の language の命令の行を席の鍵の形（server_command_key）で（行が無ければ値なし）。
    [[nodiscard]] std::optional<std::string_view>
    language_server_command(core::Language language) const;
    // 知らせに出す言語の名前（いまの文書の言語がこの席の命令の行なら文書の言語・ほかは席の言語）。
    [[nodiscard]] core::Language noticed_language(LanguageServerSlot slot) const;
    void resume_language_servers();
    void consider_language_server(core::Language language);
    void yield_language_server();
    [[nodiscard]] std::optional<ServerLaunch> wanted_language_server(core::Language language);
    // root（2026-11-22 の追補・段 S3・#1960）: document_root はアクティブな文書の root（設定の root
    // を上限に印を探した答え → 設定の root か文書のフォルダ・まだ分からなければ理由）、seek は印を
    // 探す頼みを 1 回だけ出し、collect は答えを覚えて決め直す（頼んでいなければ port を呼ばない）。
    // held_root は reconcile が hold_language_root で 1 回決めた値が今も同じ鍵なら読み、違えば
    // document_root（#1944 のレビュー L1）。
    [[nodiscard]] std::expected<core::FilePath, LanguageRootGap>
    document_root(core::Language language) const;
    [[nodiscard]] std::expected<core::FilePath, LanguageRootGap>
    held_root(core::Language language) const;
    void hold_language_root(core::Language language);
    [[nodiscard]] bool holds_language_root(core::Language language) const;
    void seek_language_root(core::Language language);
    void collect_language_roots();
    [[nodiscard]] bool has_language_server_command(core::Language language) const;
    [[nodiscard]] std::optional<ServerLaunch>
    language_server_launch(core::Language language, const core::FilePath &root) const;
    void start_language_server(LanguageServerSlot slot, core::Language language,
                               std::string command, ServerLaunch launch);
    // 席 slot がアクティブな文書を受ける・開いているなら、補完・hover・定義の答えを消す（止める・
    // 譲る道の入口で呼ぶ・ほかの席を止めてもアクティブな文書の答えは残す・#1916 のレビュー R1）。
    void drop_language_answers_of(LanguageServerSlot slot);
    void stop_language_server(LanguageServerSlot slot);
    void shut_language_server(LanguageServerSlot slot);
    void send_lsp_request(LanguageServerSlot slot, LspRequestKind kind,
                          const core::JsonValue &params, PendingLspContext context = {});
    void send_lsp_cancel(LanguageServerSlot slot, std::int64_t id);
    void language_server_failed(LanguageServerSlot slot, core::UiMessage message);
    void collect_language_server();
    void receive_server(LanguageServerSlot slot, const ServerStarted &started);
    void receive_server(LanguageServerSlot slot, const ServerMessage &message);
    void receive_server(LanguageServerSlot slot, const ServerExited &exited);
    void receive_server(LanguageServerSlot slot, const ServerFailed &failed);
    // 標準エラーの塊は記録へ（ADR 0160 の 2026-11-22 の追補・LSP 段 S8）。
    void receive_server(LanguageServerSlot slot, const ServerErrorOutput &output);
    void end_language_server(LanguageServerSlot slot);
    void receive_lsp(LanguageServerSlot slot, const core::LspResponse &response);
    void receive_lsp(LanguageServerSlot slot, const core::LspNotification &notification);
    void receive_lsp(LanguageServerSlot slot, const core::LspRequest &request);
    // `$/progress` の 1 通を席の token ごとの今の値へ写す（追補）。
    void receive_progress(LanguageServerSlot slot, core::LspProgressValue value);
    // 席 slot の言語（記録の行の頭・止めた後の残りは今の文書の言語）。
    [[nodiscard]] core::Language slot_language(LanguageServerSlot slot) const;
    // 読まずに捨てる出来事のうち記録に残すもの（#1950 のレビュー M1）。止めた席の port が返した
    // 残りと、同じ集めの中で止めた後に来た出来事の、標準エラーの塊と showMessage / logMessage
    // だけを language の行として記録に足す。状態・知らせ・答えは動かさない。
    void log_unread(LanguageServerSlot slot, core::Language language, const ServerEvent &event);
    // 記録を無題のタブに写して開く（追補・F1 の一覧と `:LspLog`）。先にたまった出来事を集め、
    // 記録が空なら 1 行知らせて開かない。
    void open_language_server_log();
    void accept(const OpenLanguageServerLog &);
    // アクティブな文書を受ける席の進み具合か起動中の 1 行（追補）。frame と hit test が同じ値を
    // 引く（language_server_status）。
    void add_language_server_status(EditorFrame &result) const;
    void accept(const LanguageServerTick &);
    void age_lsp_requests(LanguageServerSlot slot);
    void expire_lsp_request(LanguageServerSlot slot, const PendingLspRequest &request);
    void answer_lsp(core::ExLspRequest request);
    // `:set language=` `:set language?`（ADR 0123 の追補 2026-11-13 の決定 8）。
    void answer_display_language(const core::ExDisplayLanguageRequest &request);
    // 文の表の 1 行を今の表示言語で（#1019）。values は置き場 {0} {1} を埋める値。
    [[nodiscard]] core::DisplayText ui_notice(core::UiMessage message) const;
    [[nodiscard]] core::DisplayText ui_notice(core::UiMessage message,
                                              std::initializer_list<std::string_view> values) const;
    void end_language_server_session();
    // 文書の同期と診断（ADR 0161 の決定 1〜3・5）。sync は running の間の apply の終わりで、閉じた
    // タブ・言語や URI や大きさの変わったアクティブな文書を `didClose` し、この意図の編集を文書
    // ごとに 1 通の `didChange` に束ね、送っていないアクティブな文書を `didOpen` する。close_all は
    // `shutdown` の前（notify）と stop（送らない）で全部を閉じて診断を片付ける。edit は編集の
    // 1 本（replace・undo・redo）が本文を置く前に呼び、診断をずらし、開いた文書なら変更を積む。
    void sync_language_server_documents(LanguageServerSlot slot, bool serves);
    void close_language_server_documents(LanguageServerSlot slot, bool notify);
    // パスの動いたタブ moved（エクスプローラーの名前の変更・#2230）の文書を、running の全部の席
    // で古い URI のまま `didClose` して診断を片付ける。開き直すのは apply の終わりの sync の 1 本
    // （アクティブな文書は新しい URI と言語で開き、ほかのタブはアクティブになったときに開く）。
    void close_moved_language_documents(std::span<const AutosaveId> moved);
    void close_moved_language_documents(LanguageServerSlot slot, std::span<const AutosaveId> moved);
    void close_language_server_document(LanguageServerSlot slot,
                                        const LanguageServerDocument &document, bool notify);
    void open_language_server_document(LanguageServerSlot slot, AutosaveId tab, std::string uri);
    void flush_language_server_changes(LanguageServerSlot slot, LanguageServerDocument &document);
    [[nodiscard]] std::optional<std::string> language_server_uri(LanguageServerSlot slot) const;
    // アクティブな文書を言語サーバーへ送れる形か（パスがあり本文が上限以下・言語は問わない）。
    [[nodiscard]] bool language_server_sendable() const;
    void language_server_edit(const core::Edit &edit);
    // 保存の成功の後（ADR 0161 の 2026-11-20 の追補）。サーバーが `save` を求め、アクティブな文書を
    // 保存したパスの URI のまま開いていれば、積んだ変更を流してから `didSave` を 1 通送る。
    void language_server_saved(const core::FilePath &path);
    // 退避番号 tab の文書（脇のタブも・#2202）を本文 text のまま path へ保存した後。
    void language_server_saved(AutosaveId tab, const core::TextBuffer &text,
                               const core::FilePath &path);
    [[nodiscard]] bool same_document_uri(std::string_view sent, std::string_view answered) const;
    void receive_diagnostics(LanguageServerSlot slot, const core::LspNotification &notification);
    void place_diagnostics(AutosaveId tab, std::vector<core::Diagnostic> diagnostics,
                           std::uint64_t version, core::DiagnosticsCount count);
    // 文脈つきの要求と答え（ADR 0190 の決定 1〜3）。本体は EditorControllerLanguageRequests.cpp。
    // requestable は要求を出せるアクティブな文書（running・能力あり・`didOpen` 済み・URI が今の
    // まま）で、未送信の変更を流してから返す。send_language_request は同じ種類の古い要求を
    // 取り消して送る。receive_answer は文脈を照合して答えを状態に置く（合わなければ捨てる・
    // 知らせない）。
    [[nodiscard]] std::optional<LanguageServerSlot>
    requestable_slot(bool ServerAbilities::*ability);
    [[nodiscard]] LanguageServerDocument &active_document_of(LanguageServerSlot slot);
    void send_language_request(LanguageServerSlot slot, LspRequestKind kind, core::JsonValue params,
                               PendingLspContext context);
    void cancel_lsp_requests(LanguageServerSlot slot, LspRequestKind kind);
    [[nodiscard]] core::LspPosition request_position(LanguageServerSlot slot) const;
    [[nodiscard]] LspRequestContext request_context() const;
    void receive_answer(LanguageServerSlot slot, const PendingLspRequest &request,
                        const core::LspResponse &response);
    // 問いと答えの使い方（ADR 0190 の決定 6〜8）。本体は EditorControllerLanguageQueries.cpp。
    // query_language は操作（F12・情報を表示）と Vim の `gd` `K` の効果が入る 1 本で、出せたら真。
    // settle_language_answers は答えが届く合図の道の中で、空の hover を知らせ、定義の答えを 1 回
    // 使って消す。hover の札は答えを状態に置いたまま shown_hover が frame に写し、消すのは入口の
    // settle_hover（使う人の操作の意図）と WindowDeactivated の 2 か所。
    void accept(const QueryLanguage &intent);
    void accept(const WindowDeactivated &);
    void perform(const core::VimLanguageQuery &effect);
    [[nodiscard]] bool query_language(core::LanguageQueryKind kind);
    void settle_hover(const EditorIntent &intent);
    void drop_hover();
    // 引数の情報の札（#1959・EditorControllerSignature.cpp）。
    void settle_typed_signature(std::string_view typed);
    void settle_signature_answer();
    void settle_signature_tip();
    // 補完の面で選んでいる行の説明の欄（#2337・EditorControllerCompletion.cpp）。
    void settle_completion_note();
    [[nodiscard]] const core::CompletionEntry *chosen_completion_entry() const;
    // 選んでいる行の説明を `completionItem/resolve` で引く（#2347・ADR 0200 の 2026-12-17 の
    // 追補・EditorControllerCompletionResolve.cpp）。意図の出口（いちばん外の意図だけ）で選んでいる
    // 行が変わったら、飛んでいる頼みを取り消して落ち着きの待ちを張り直す（settle_note_wait）。
    // 待ちが切れた合図で、その行だけを頼む（accept(CompletionNoteTick)）。答えは
    // take_completion_note が同じ面の同じ項目の候補に足す。
    void accept(const CompletionNoteTick &);
    void settle_note_wait();
    void cancel_note_resolve(const core::JsonValue *keep);
    [[nodiscard]] std::optional<std::int64_t>
    note_resolve_flying(LanguageServerSlot slot, const core::JsonValue *item) const;
    void take_completion_note(const PendingLspRequest &request, const core::LspResponse &response);
    [[nodiscard]] const CompletionNoteAnswer *
    note_answer_of(const core::CompletionEntry &entry) const;
    [[nodiscard]] bool note_wanted(const core::CompletionEntry &entry) const;
    [[nodiscard]] std::string_view note_detail(const core::CompletionEntry &entry) const;
    [[nodiscard]] bool signature_allowed() const;
    [[nodiscard]] bool invoke_signature_help();
    [[nodiscard]] std::optional<core::LspSignature> shown_signature(const EditorFrame &frame) const;
    void drop_signature_tip() noexcept;
    // 整形の答えを当てる（#1993・EditorControllerFormatting.cpp）。
    void settle_formatting_answer();
    [[nodiscard]] core::OffsetRange formatting_range() const;
    void leave_visual_for_formatting();
    [[nodiscard]] bool server_edit_interrupts() const noexcept;
    [[nodiscard]] bool server_edit_stale(const LspRequestContext &asked) const;
    [[nodiscard]] std::optional<core::UiMessage>
    formatting_refusal(const LanguageFormatting &answered) const;
    // 列の単位（履歴の件が列の形 core::EditTrace を持つ単位・#2384）の undo と redo で、もう 1 つの
    // 枠とマークを単位の列で直し、操作中の枠の窓の先頭の行頭を返す（kept の単位だけ・#2243）。
    // 本文の写しは改行のある編集と kept の先頭のためだけに作る。
    // applied は今の本文に効く向きの編集（undo は履歴の単位を入れ替えた undone・写さずに渡す）、
    // next は後の本文。
    [[nodiscard]] std::optional<core::Offset> follow_unit(const core::EditTrace &trace,
                                                          const core::Edit &applied,
                                                          core::HistoryDirection direction,
                                                          const core::TextBuffer &next);
    // 名前の変更（#2004・ADR 0194 の決定 7・EditorControllerRename.cpp）。F2・`grn`・操作が
    // request_rename_target へ入り、変えられる所の答え（無ければすぐ）で入力行を開き、Enter で
    // 名前の変更を頼み、答えを apply_workspace_edit の 1 本で当てる。
    [[nodiscard]] bool request_rename_target();
    void settle_rename_target_answer();
    void open_rename_line(std::string initial, const LspRequestContext &context);
    [[nodiscard]] std::string rename_word() const;
    void submit_rename(const core::SearchLine &line);
    void request_rename(const std::string &name, const LspRequestContext &context);
    [[nodiscard]] std::vector<OpenedRevision> opened_revisions(LanguageServerSlot slot) const;
    void settle_rename_answer();
    // 言語サーバーの編集（WorkspaceEdit）を当てる 1 本（#2004・ADR 0194 の決定 4・5・
    // EditorControllerWorkspaceEdit.cpp）。先に全部を検査し（1 つでも断れば 1 つも変えずに理由の
    // 1 行）、ファイルごとにタブへ切り替えて replace を 1 回ずつ当て、頼んだタブへ戻る。
    std::expected<std::vector<AutosaveId>, core::DisplayText>
    apply_workspace_edit(const core::LspWorkspaceEdit &edit, const LspEditContext &context,
                         core::LspPositionEncoding encoding, ServerEditOrigin origin);
    [[nodiscard]] core::DisplayText
    server_edit_refusal(core::LspWorkspaceEditFailure failure) const;
    [[nodiscard]] std::expected<std::vector<ServerEditFile>, core::DisplayText>
    server_edit_files(const core::LspWorkspaceEdit &edit, const LspEditContext &context,
                      ServerEditOrigin origin);
    [[nodiscard]] std::expected<void, core::DisplayText>
    resolve_server_edit(std::vector<ServerEditFile> &files, const core::LspFileEdits &file,
                        const LspEditContext &context);
    [[nodiscard]] std::expected<std::variant<AutosaveId, UnopenedFile>, core::DisplayText>
    server_edit_place(const core::FilePath &path);
    [[nodiscard]] std::expected<void, core::DisplayText>
    server_edit_check(AutosaveId tab, const core::LspFileEdits &file, const LspEditContext &context,
                      const core::FilePath &path) const;
    [[nodiscard]] std::expected<void, core::DisplayText>
    reach_server_edit_tabs(const std::vector<ServerEditFile> &files);
    [[nodiscard]] std::expected<void, core::DisplayText>
    reach_server_edit_tab(const ServerEditFile &file);
    using ServerEditSource = std::tuple<const core::TextBuffer *, core::Offset, DisplayInquiry>;
    [[nodiscard]] std::optional<ServerEditSource>
    server_edit_source(const ServerEditFile &file) const;
    [[nodiscard]] std::expected<std::string, core::DisplayText>
    rename_initial(const LanguageRenameTarget &answered) const;
    [[nodiscard]] std::expected<void, core::DisplayText>
    place_server_edit_spans(std::vector<ServerEditFile> &files,
                            core::LspPositionEncoding encoding) const;
    std::vector<AutosaveId> run_server_edits(std::vector<ServerEditFile> files,
                                             LanguageServerSlot slot);
    void enter_server_edit_file(ServerEditFile &file);
    void switch_for_server_edit(AutosaveId tab);
    void announce_server_edit_target(LanguageServerSlot slot);
    void restore_recency(std::vector<AutosaveId> order, AutosaveId origin,
                         const std::vector<AutosaveId> &opened);
    // クイックフィックス（#2005・ADR 0194 の決定 8〜10・EditorControllerCodeActions.cpp）。Ctrl+.・
    // `gra`・操作が request_code_actions へ入り、答えは held_code_actions_ に控えて Ctrl+P の一覧を
    // 記号 `=` で開く。選ぶと edit → command の順（edit が無く resolve を名乗れば resolve
    // で引く）。 `workspace/executeCommand`
    // の答えを待つ間（待つ列にその要求がある間）だけ、サーバーからの `workspace/applyEdit` を
    // apply_workspace_edit の 1 本で当てる。
    [[nodiscard]] bool request_code_actions();
    [[nodiscard]] core::OffsetRange code_action_range() const;
    [[nodiscard]] core::JsonValue code_action_context(const core::OffsetRange &range,
                                                      core::LspPositionEncoding encoding) const;
    void settle_code_actions_answer();
    void append_code_action_choices(std::vector<core::CommandChoice> &entries) const;
    [[nodiscard]] bool code_actions_shown() const;
    void choose_code_action(const core::CommandChoice &choice);
    void run_code_action(const core::LspCodeAction &action, const LspEditContext &context,
                         core::LspPositionEncoding encoding);
    void settle_code_action_resolve_answer();
    [[nodiscard]] const core::LspCommand *
    sendable_command(LanguageServerSlot slot, const std::optional<core::LspCommand> &command) const;
    void send_execute_command(LanguageServerSlot slot, const core::LspCommand &command,
                              const LspEditContext &context);
    [[nodiscard]] LspEditContext advanced_context(LspEditContext context,
                                                  const std::vector<AutosaveId> &tabs) const;
    [[nodiscard]] std::optional<OpenedRevision> opened_revision_at(LanguageServerSlot slot,
                                                                   std::size_t position) const;
    [[nodiscard]] bool awaits_chosen_fix(LanguageServerSlot slot) const;
    void settle_execute_command_answer(const core::LspResponse &response);
    void answer_apply_edit(LanguageServerSlot slot, const core::LspRequest &request);
    [[nodiscard]] std::optional<std::string_view>
    apply_edit_refusal(LanguageServerSlot slot, const core::LspRequest &request);
    void renew_awaited_command(LanguageServerSlot slot, const std::vector<AutosaveId> &tabs);
    void flush_language_server_documents(LanguageServerSlot slot);
    [[nodiscard]] std::optional<std::string> shown_hover() const;
    // 診断の跳び・札・一覧（#1939・EditorControllerDiagnostics.cpp）。操作（F8・Shift+F8・診断を
    // 表示・診断の一覧）と Vim の `]d` `[d` `gl` の効果が run_diagnostic_command の 1 本へ入る。
    // 札は hover の札と同じ欄（LanguageAnswers の hover）に置き、同じ道（settle_hover）で消える。
    // 一覧は面を開くときに append_diagnostic_choices が候補と palette_diagnostics_ を 1 回作る。
    // run_diagnostic_command は跳べた・札を出せた・一覧を開いたときに真（Vim の鍵の成功の歩）。
    void accept(const RunDiagnosticCommand &intent);
    void perform(const core::VimDiagnosticCommand &effect);
    [[nodiscard]] bool run_diagnostic_command(core::DiagnosticCommand command, std::size_t count);
    // 診断の始まりへキャレットを置く（跳ぶ前の位置を `''` に覚える）。Vim
    // の鍵の効果の中かで置き方を 分ける 1 か所で、`]d` と `.nibrc` の保存の断り（#2472）が通る。
    void land_caret(core::Offset landing);
    [[nodiscard]] bool step_diagnostic(bool forward, std::size_t count);
    [[nodiscard]] bool show_diagnostic_tip(core::Offset at);
    void open_diagnostic_list();
    void append_diagnostic_choices(std::vector<core::CommandChoice> &entries);
    [[nodiscard]] std::span<const core::Diagnostic> tab_diagnostics(std::size_t tab) const;
    void append_tab_diagnostics(std::size_t tab, std::string_view name,
                                std::vector<core::CommandChoice> &entries);
    [[nodiscard]] std::optional<PaletteDiagnostic>
    palette_diagnostic_of(const core::CommandChoice &choice) const;
    void land_palette_diagnostic(const core::CommandChoice &choice);
    // Vim のマークの一覧と `:delmarks`（#1932・ADR 0197 の決定 1〜5・EditorControllerMarks.cpp）。
    // 一覧は面を開くときに append_mark_choices が候補と palette_vim_marks_ を 1 回作る。選ぶと
    // land_palette_mark が `''` を置いて桁まで跳ぶ。一覧の上の toggle_bookmark は
    // delete_listed_mark がマークを消す。`:marks {字}` の当たりの無い要求は marks_requested が E283
    // で断る。
    void append_mark_choices(std::vector<core::CommandChoice> &entries);
    [[nodiscard]] std::optional<PaletteVimMark>
    palette_vim_mark_of(const core::CommandChoice &choice) const;
    void land_palette_mark(const core::CommandChoice &choice);
    void delete_listed_mark();
    void run_delmarks_request(const core::ExDelmarksRequest &request);
    [[nodiscard]] bool marks_requested(const core::ExPaletteRequest &request);
    // 状態を見るだけの Vim の命令（#2193 の段 2・ADR 0197 の 2026-12-16 の追補・
    // EditorControllerVimLists.cpp）。Ex の `:reg` `:ju` `:changes` `:mes` `:f` `:as` `:pw` と鍵の
    // `Ctrl-G` `ga` は run_view_request の 1 本を通る。一覧は Ctrl+P の面の `"` `<` `>` `|` で、
    // 候補は見せるときに settle_view_lines が 1 回だけ作る（打鍵・起動・開く・保存の道では作ら
    // ない）。選んでも跳ばずに面を閉じる。知らせの履歴は意図の出口で record_message が集める（窓が
    // 閉じるまで・上限 200・ファイルに書かない）。
    void run_view_request(const core::ExViewRequest &request);
    [[nodiscard]] bool settle_view_lines();
    void append_view_choices(core::PaletteScope scope, std::vector<core::CommandChoice> &entries);
    [[nodiscard]] std::vector<std::string> register_view_lines();
    [[nodiscard]] core::DisplayText file_information() const;
    // `"%` の本文（#769）。今の文書のパスを `:f` と同じ綴りで（無題は空）。
    [[nodiscard]] std::string_view vim_file_name() const noexcept;
    void answer_working_folder();
    void record_message();
    void remember_message(const core::DisplayText &message);
    [[nodiscard]] std::optional<core::DisplayText> palette_subject(core::PaletteScope scope) const;
    [[nodiscard]] core::VimRegister clipboard_register();
    // 参照の一覧（#1947・ADR 0191 の決定 4・EditorControllerReferences.cpp）。答えは
    // held_references_ に控えて Ctrl+P の一覧を記号 `&` で開き、`&` を見せるときに
    // append_reference_choices が候補と palette_references_ を 1 回作る。選ぶと定義と同じ着地の 1
    // 本（land_location）。
    void settle_references_answer();
    void append_reference_choices(std::vector<core::CommandChoice> &entries);
    [[nodiscard]] std::optional<PaletteReference>
    palette_reference_of(const core::CommandChoice &choice) const;
    void land_palette_reference(const core::CommandChoice &choice);
    void land_palette_choice(const core::CommandChoice &choice);
    // 記号の一覧（#1955・ADR 0191 の決定 5・同じ EditorControllerReferences.cpp）。答えは
    // held_symbols_ に控えて記号 `%` で開き、候補の指す所は参照と同じ形の
    // palette_symbols_（選ぶ道と プレビュー欄は palette_reference_of が出どころで列を選ぶ 1 本）。
    void settle_symbols_answer();
    void use_symbols_answer(LanguageSymbols answered, bool listing);
    void keep_symbols_answer(LanguageSymbols answered);
    void append_symbol_choices(std::vector<core::CommandChoice> &entries);
    // 参照と記号の候補は、その記号を見せるときにだけ作り、同じ一覧の間は 1 回だけ作って持つ
    // （#1958 のレビュー R1）。`%` は今の文書の今の改訂の答えだけを見せ、違えば頼み直す（決め 4）。
    void settle_listed_answers();
    void show_held_symbols(bool listing);
    void reset_listed_answers();
    void extend_palette(const std::vector<core::CommandChoice> &more);
    // `:e {名前}` の「新しいファイル」の候補（#2538・ADR 0064 の 2026-12-29 の追補）。解いた先に
    // タブもファイルも無く、その名前で空の文書を開けるときだけ値がある。印を読むのは面を開くときの
    // この 1 回だけで、打鍵では作り直さない。
    [[nodiscard]] std::optional<core::CommandChoice> new_file_choice(std::string_view typed) const;
    [[nodiscard]] bool palette_scope_is(core::PaletteScope scope) const;
    [[nodiscard]] bool held_symbols_current() const;
    [[nodiscard]] const std::vector<PaletteReference> *
    listed_references_of(core::PaletteOrigin origin) const noexcept;
    // 一覧の中の空の 1 行と、参照の一覧が何を頼んだ答えか（#1958 の決め 2・3）。
    [[nodiscard]] std::optional<core::DisplayText>
    palette_empty_line(core::PaletteScope scope) const;
    [[nodiscard]] std::optional<bool> palette_listed_empty(core::PaletteScope scope) const;
    [[nodiscard]] std::optional<core::DisplayText> requested_subject() const;
    [[nodiscard]] std::optional<core::DisplayText>
    held_references_subject(core::PaletteScope scope) const;
    void fill_palette_hint(CommandPaletteView &view, const core::CommandPalette &palette) const;
    // 参照の答えを控えた文書を言語サーバーが閉じたら控えを捨てる（#1954 のレビュー R1）。
    void forget_listed_answers(AutosaveId document);
    // URI → ファイルと開いているタブの本文（URI が変わったときだけ引く）。
    using ListedFile = std::pair<std::optional<core::FilePath>, const core::TextBuffer *>;
    [[nodiscard]] ListedFile listed_file_of(const std::string &uri) const;
    [[nodiscard]] const ListedFile &
    listed_file_in(std::vector<std::pair<std::string_view, ListedFile>> &seen,
                   const std::string &uri) const;
    // 言語サーバーは動いているが、アクティブな文書を受ける席がその能力を持たない（決定 2）。
    [[nodiscard]] bool lacks_ability(bool ServerAbilities::*ability) const;
    [[nodiscard]] core::UiMessage unanswered_notice(core::LanguageQueryKind kind) const;
    // プレビューのリンクの札（施主決定 D105・D106・#1869 の段 L2・EditorControllerLinkCard.cpp）。
    // 開くのは ClickPreviewLink、閉じるのは札の意図と入口の close_link_card_before（札の意図と
    // 使う人の操作でない意図のほか）。web と mail は LinkOpenPort、document は open_listed の 1
    // 本。
    void accept(const ClickPreviewLink &intent);
    void accept(const ActOnLinkCard &intent);
    void close_link_card_before(const EditorIntent &intent);
    // 札を開いたタブがアクティブでなくなったら札を消す（#1876 のレビュー R1）。
    void drop_stale_link_card();
    [[nodiscard]] AutosaveId active_tab_id() const;
    // frame に載せる札（見せている結果の同じ要素に同じリンクがある間だけ）。
    [[nodiscard]] std::optional<LinkCardView> shown_link_card() const;
    void open_link_card(const LinkCardView &card);
    void open_link_document(std::string_view path);
    void copy_link_card(const LinkCardView &card);
    // 同じ文書の `#見出し` のリンク（段 L3）。名札の列で引いた見出しの元の行の頭へキャレットを置き
    // （`''` に前の位置）、全面ではプレビューの送りもその見出しへ。見つからなければ 1 行知らせる。
    void jump_to_heading(std::string_view fragment);
    // WorkCompleted の道で開く頼みの結果を引き、失敗を 1 行知らせる（頼んでいなければ呼ばない）。
    void collect_link_opens();
    // プレビューの表の横の送り（#1883・施主決定 D107・EditorControllerPreview.cpp）。送りの量は
    // 文書の値（EditorState::table_scrolls）、つかみとマウスを載せた棒は窓の値。
    void accept(const ScrollPreviewTable &intent);
    void accept(const HoverPreviewTable &intent);
    void adopt_table_scrolls(std::size_t tables);
    void drop_table_pointer();
    [[nodiscard]] std::optional<std::int32_t>
    table_scroll_moved(const ScrollPreviewTable &intent, std::int32_t from,
                       const std::optional<PreviewTableGrip> &grip);
    // つまみを明るく描く表（つかんでいる表、無ければマウスを載せた棒の表）。
    [[nodiscard]] std::optional<std::size_t> preview_table_lit() const;
    void settle_language_answers(LspRequestKind kind);
    void settle_hover_answer();
    void settle_definition_answer();
    void land_definition(const LanguageDefinition &definition);
    // file の at へ跳ぶ 1 本（定義と参照・開いていなければ開いてから・`''` を置く）。
    void land_location(const core::FilePath &file, const LspLanding &at);
    // 答えを使ってよい状態か（#1843 のレビュー R1〜R3）。faces_closed は入力行・面・右クリックの
    // メニュー・IME の変換・補完の面が開いていない。awaits_nothing
    // は問いを出したときと同じ「何も待って いない」状態（Vim は NORMAL
    // でオペレータ・回数・レジスタ・次の鍵の待ちが無い／通常モードは
    // 選択の起点が問いのときのまま）。
    [[nodiscard]] bool faces_closed() const noexcept;
    [[nodiscard]] bool awaits_nothing() const noexcept;
    // Vim が次の鍵を待っているか（回数・オペレータ・1 鍵の待ち・レジスタの名指し・イージー
    // モーション・INSERT の `Ctrl-o`・`map` の左辺の途中）。通常モードは偽。awaits_nothing と
    // user_midway（読みとごみ箱の結果を留める・整形を当てない）が読む 1 本（#1997 の 2 回目の
    // レビュー P2・#2241）。待ちの種類を足すときはここだけに足す。
    [[nodiscard]] bool vim_waits_for_key() const noexcept;
    // 自動退避の合図（ADR 0137 の決定 1・2）。WorkCompleted と同じく使う人の操作の途中の状態を
    // 動かさない。
    void accept(const AutosaveTick &);
    // 計画を回して store と discard を頼み、帳面を進める（決定 2）。合図と復元の直後が呼ぶ。
    void autosave_now();
    // 計画の仕事を頼み、帳面を進める（autosave_now と back_up_before_defect の 1 本）。上限を超えて
    // 書かない文書があれば偽。
    bool run_autosave_steps(const std::vector<std::pair<AutosaveId, AutosaveStep>> &plan);
    // 起動の問いの答え（決定 6）。戻すのは覚えた残骸を順に読み、開くのと同じ復号で帯の末尾に
    // 未保存のタブとして足し、最初に戻したタブをアクティブにする。読めない残骸は 1 行知らせて
    // 飛ばす。戻したタブは直後に退避を頼んでから forget する。どちらの答えも残骸を全部 forget
    // する。
    void accept(const RestoreAutosave &);
    void accept(const DiscardAutosave &);
    // 1 本の残骸を読んで復号した束。読めない・復号できなければ値なし。
    [[nodiscard]] std::optional<DocumentState> restored_bundle(const AutosaveRemnant &remnant);
    // 戻す文書とディスクの様子。名前が在ってファイルが無ければ「まだ書いていない」（#2533）。
    [[nodiscard]] DiskState restored_disk(const std::optional<core::FilePath> &path) const;
    // 計画が store にした 1 タブを帯から探して頼む。まだ読んでいない文書は計画が store にしない。
    void store_planned(AutosaveId id);
    // 1 タブの本文を保存と同じ符号化で写して頼む（決定 4）。頼めたら真で、呼び手が帳面に
    // 印を覚える。
    [[nodiscard]] bool store_autosave(AutosaveId id, const core::TextBuffer &text,
                                      const Document &document, core::TextPosition caret);
    // worker の失敗を引き、成功するまで 1 回だけ知らせる（決定 4）。
    void collect_autosave();
    void notify_autosave_failure();
    void notify_autosave_oversized(AutosaveId id);
    // 帯（ADR 0056 の決定 2・3・8）。帯の幅・ホイール・マウスを載せた要素。
    void accept(const TitleBarWidth &intent);
    void accept(const ScrollTabs &intent);
    void accept(const PointTitleBar &intent);
    // タブの札（#1789・ADR 0056 の #1789 の追補）。合図で待っていたタブにまだ載っていれば出す。
    // 消すのは入口の settle_tab_tip の 1 か所で、使う人の操作の意図（not_user_operation でない
    // 意図）が来たら写す前に消す。札を出しているタブは shown_tab_tip が frame に写す。
    void accept(const TabTipTick &intent);
    // キャレットの動きの合図（ADR 0192 の決定 3）。進みを覚えて frame に載せるだけで、状態を
    // 変えない。
    void accept(const CaretMotionTick &intent);
    // 起動画面の遊びの演出（ADR 0203 の決定 1〜5・翻訳単位は EditorControllerIdlePlay.cpp）。合図
    // IdlePlayTick を数えて始め・止める。入口の settle_idle_play_before
    // は使う人の操作の意図（is_signal でない意図）で止め、意図はそのまま今の道へ流す。出口の
    // settle_idle_play は「数える場面か」が
    // 変わったときだけタイマーの頼みを立てる。follow_idle_play は動きの合図が運ぶ経過を置き、戻りの
    // 約 0.15 秒を過ぎたら演出を消す。
    void accept(const IdlePlayTick &intent);
    void settle_idle_play_before(const EditorIntent &intent);
    void settle_idle_play(bool shown);
    [[nodiscard]] bool idle_play_ground() const noexcept;
    void follow_idle_play(core::CaretMotionClock play);
    void begin_idle_play(std::uint32_t input);
    void leave_idle_play() noexcept;
    [[nodiscard]] std::optional<core::IdlePlayView> idle_play_view() const;
    void settle_tab_tip(const EditorIntent &intent);
    void hide_tab_tip();
    [[nodiscard]] std::optional<std::size_t> shown_tab_tip() const;
    // 帯の配置の入力（96 DPI・幅は DIP・決定 8）と、送り量をアクティブなタブが見える所へ直す
    // 1 本（切り替え・新しいタブ・閉じる・開く・帯の幅のたび）。帯の幅がまだ 0 なら送り量は 0。
    [[nodiscard]] core::TitleBarInput title_bar_input() const;
    void reveal_active_tab();
    // 開く（決定 5）の枝の材料。同じファイルを開いているタブの帯の位置・何も書いていない無題か。
    [[nodiscard]] std::optional<std::size_t> open_tab_of(const core::FilePath &path) const;
    // 同じ文書か（経路の文字列か実体の名前・ADR 0056 の 2026-12-18 の追補・#2352）の 1 本と、
    // それで探す帯の位置（skipped の位置は見ない）。
    [[nodiscard]] bool same_document(const std::optional<core::FilePath> &tab_path,
                                     const std::optional<FileIdentity> &tab_identity,
                                     const core::FilePath &path,
                                     const std::optional<FileIdentity> &identity) const;
    [[nodiscard]] std::optional<std::size_t>
    document_tab_of(const core::FilePath &path, const std::optional<FileIdentity> &identity,
                    std::optional<std::size_t> skipped) const;
    // 読んだ実体の名前を、同じ経路の着地（全文検索の当たり・定義・参照）に覚えさせる。
    [[nodiscard]] bool repeats_server_edit(const std::vector<ServerEditFile> &files,
                                           const std::variant<AutosaveId, UnopenedFile> &place,
                                           const core::FilePath &placed) const;
    [[nodiscard]] core::FilePath placed_path(const std::variant<AutosaveId, UnopenedFile> &place,
                                             const core::FilePath &path) const;
    void identify_landing(const core::FilePath &path, const std::optional<FileIdentity> &identity);
    // 同じファイルを別の綴りで開いているという 1 行（position のタブの経路を差し込む）。
    void tell_same_file(std::size_t position);
    [[nodiscard]] bool blank_untitled() const;
    // 揃った本文でまだ読んでいないタブを束に置き換える。読めなければ帯から外して 1 行知らせる。
    [[nodiscard]] TabReach loaded_tab(std::size_t position,
                                      std::expected<OpenedDocument, FileFailure> document);
    // 出ていく前に文書の上の一時の値を閉じる（入力行・検索の preview・IME の変換中の文字列）。
    void leave_document();
    // 入ってきた文書のスクロールを今の窓の行数で収め、NORMAL のキャレットを文字の上へ寄せる。
    void enter_document();
    // まだ読んでいない文書を読む 1 本（ADR 0059 の決定 5・ADR 0159 の追補 1）。帯の位置 position が
    // 読み込み済みかアクティブなら reached。まだ読んでいない文書は読みの port に頼み、同期に揃えば
    // 束に置き換えて reached、読めなければ帯から外して 1 行知らせて dropped、裏へ回れば reading
    // （タブは帯に残り、揃ったらそのタブへ切り替える）。範囲の外は dropped（何もしない）。タブが
    // 切り替わる入口（SwitchTab・WalkRecentTab・CloseTab の後の隣・起動）は状態を動かす前に
    // これを呼ぶ。
    [[nodiscard]] TabReach reach_tab(std::size_t position);
    // アクティブを閉じて隣へ移る（隣を reach_tab で読む・1 本も残らなければ空の無題）。
    void close_active_tab();
    void close_toward_reading(std::size_t active, std::size_t neighbour);
    // 読めなかったタブの知らせ（ADR 0059 の「知らせの文言」）。同じ意図の中の件数を数える。
    void report_unreached(const core::FilePath &path);
    // 起動で前回のタブを戻す（ADR 0059 の決定 6 と「手順」）。ファイルの引数が無いときだけ。
    void restore_session();
    void restore_tabs(const Session &session);
    // 入力行の Enter の写し先（ADR 0032 の決定 3）。選択肢が増えたら std::visit がここで
    // 足りずコンパイルが落ちる（CPP-002）。検索だけが engine へ鍵を 1 つ送る。
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const core::CommandLine &line);
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const core::CommandPalette &palette);
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const core::SearchLine &line);
    // Vim の `/` `?` の確定（検索だけが engine へ鍵を送る）。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    submit_vim_search(const core::SearchLine &line);
    // `:s///c` の問いの Enter は答えではない（Vim は無視する・ADR 0168 の決定 6）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const SubstituteQuestion &question);
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const JumpCharacter &line);
    [[nodiscard]] std::optional<core::VimRepeatFailure> submit(const TrashQuestion &question);
    [[nodiscard]] std::optional<core::VimRepeatFailure> submitted_command();
    [[nodiscard]] std::optional<core::VimRepeatFailure> confirmed_command();
    // あふれた入力の確定を断ったら真（入力行を閉じて知らせる・#1568）。
    [[nodiscard]] bool refused_overflow();
    void remember(const core::CommandLine &line);
    void remember(const core::SearchLine &line);
    void remember(const core::CommandPalette &palette);
    void remember(const SubstituteQuestion &question);
    void remember(const JumpCharacter &line);
    void remember(const TrashQuestion &question);
    // `:s///c` の問い（ADR 0168 の決定 6・本体は EditorControllerCommand.cpp と畳みの
    // EditorControllerVim.cpp）。開いている問い（無ければ空）・文字を答えとして読む（問いが開いて
    // いれば真）・答えを engine の 1 歩で写す・答え以外の意図の前に `q` と同じに終える（入口の
    // 1 か所）・終えるときに置いた分を 1 つの undo の単位に畳む（改訂番号は問いの間のどの値より
    // 大きい・ADR 0168 の追補 段 2a）。
    [[nodiscard]] const SubstituteQuestion *substitute_question() const noexcept;
    // エクスプローラーのファイル操作（#1014・ADR 0204）。入口は begin_explorer_action の 1 本
    // （面の鍵と RunExplorerAction）。名前の入力行の Enter は submit_explorer_name、ごみ箱の問いの
    // 文字は answered_trash、裏の結果は collect_trashes。
    void accept(const RunExplorerAction &intent);
    void begin_explorer_action(ExplorerAction action);
    [[nodiscard]] std::optional<core::FilePath> explorer_entry_path() const;
    [[nodiscard]] std::optional<core::FilePath> explorer_new_place() const;
    void open_explorer_naming(ExplorerAction action);
    void open_explorer_entry_line(ExplorerAction action);
    [[nodiscard]] bool explorer_entry_reading(const core::FilePath &path) const;
    void ask_explorer_trash(const core::FilePath &path);
    [[nodiscard]] const TrashQuestion *trash_question() const noexcept;
    [[nodiscard]] bool answered_trash(std::string_view utf8);
    [[nodiscard]] bool declined_trash();
    void end_trash_question_before(bool keeps);
    void submit_explorer_name(const core::SearchLine &line);
    void create_explorer_file(const core::FilePath &folder, const std::string &name);
    void create_explorer_folder(const core::FilePath &folder, const std::string &name);
    void rename_explorer_entry(const core::FilePath &path, const std::string &name);
    void outdate_autosave(AutosaveId id);
    void notify_entry_failure(FileEntryFailure failure, const std::string &name);
    void follow_explorer_change(const core::FilePath &folder, std::optional<core::FilePath> wanted);
    void select_wanted_explorer_row(const core::FilePath &folder);
    void collect_trashes();
    void settle_trashes();
    void settle_trash_outcome(const TrashOutcome &outcome);
    void collect_shell_requests();
    void settle_trashed(const core::FilePath &gone);
    void follow_gone_entry(const core::FilePath &gone);
    [[nodiscard]] std::pair<std::size_t, std::size_t>
    close_trashed_tabs(const core::FilePath &gone);
    void finish_trashed_close(bool any_closed, bool close_active);
    void run_explorer_command_key(ExplorerKeyKind key);
    // 木の右クリックのメニュー（#1014・ADR 0204 の決定 4）。開くのは右クリックとメニューキー、
    // 選んだ行は begin_explorer_action の 1 本へ。
    void accept(const OpenExplorerMenu &intent);
    void run_explorer_menu_row(core::EditorOperation operation);
    [[nodiscard]] std::string menu_row_key(const ContextMenuOpen &menu,
                                           core::EditorOperation operation) const;
    [[nodiscard]] bool answered_question(std::string_view utf8);
    // イージーモーション（ADR 0163・EditorControllerEasyMotion.cpp）。1
    // 文字の入力行の文字を跳び先の
    // 文字として流す（行が開いていれば真）・意図の出口で行を開閉して印を捨てるかを決める 1 か所。
    [[nodiscard]] bool answered_jump(std::string_view utf8);
    void settle_easymotion(const EditorIntent &intent);
    void settle_jump_line();
    void settle_labels(const EditorIntent &intent);
    void dropped_easymotion();
    void answer_question(core::SubstituteReply reply);
    void record_question_key(const core::VimKey &key);
    void end_question_before(const EditorIntent &intent);
    void merge_question_edits(const SubstituteQuestion &question, core::Offset restore);
    void submit_palette(const core::CommandPalette &palette);
    [[nodiscard]] std::optional<core::VimRepeatFailure> evaluate_command(std::string_view text);
    [[nodiscard]] std::expected<core::ExResult, core::ExEvaluationFailure>
    evaluated_ex(std::string_view text) const;
    // Ex の評価と `.nibrc` の重ねが読む窓の状態（#1525・#2373）。
    [[nodiscard]] core::ExWindowState ex_window_state() const;
    [[nodiscard]] std::expected<core::ExResult, core::ExEvaluationFailure>
    executed_ex(std::string_view text);
    void list_font_families();
    // オペレータ待ちの `:` の確定（ADR 0022 の追補 #1549）。
    [[nodiscard]] std::optional<core::VimRepeatFailure> operator_command(const std::string &text);
    [[nodiscard]] bool refused_operator_command(
        std::string_view text,
        const std::expected<core::ExResult, core::ExEvaluationFailure> &result);
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    operator_closed_in_place(const std::string &text);
    // オペレータ待ちの `:s` `:d` `:y` `:g`（ADR 0168 の追補 16 と段 3a）。命令の前のキャレットから
    // 後のキャレットまで。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    operator_line_edited(const std::string &text, const VimStepSource &source);
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    ran_ex_result(std::string_view text,
                  const std::expected<core::ExResult, core::ExEvaluationFailure> &result);
    // Ex の行の断り（#2343）。範囲を歩いてから message を知らせる。
    [[nodiscard]] core::VimRepeatFailure
    refused_ex_line(const std::optional<core::ExRangeWalk> &walk, core::DisplayText message);
    // 写した答えの知らせと、複数の引数の `:set` が途中で止まった断り（#1561）。
    [[nodiscard]] std::optional<core::VimRepeatFailure>
    noted_ex_result(std::string_view text, const core::ExResult &result);
    // Ex の答えが保存する設定（`settings` の欄に字下げの値と 'whichwrap' を重ねた値・ADR 0196 の
    // 2026-12-09 の追補）。保存する値が無ければ値なし。
    [[nodiscard]] std::optional<core::EditorSettings>
    saved_ex_settings(const core::ExResult &result) const;
    // Vim の入力行（`:` `/` `?`）が開かれた後、意図の出口で入力行が閉じているか別の面に置き換わって
    // いれば、保留のオペレータと始め直していない `Ctrl-o` の印を捨てる 1 か所（#1549・#1569）。
    void settle_vim_line();
    [[nodiscard]] bool vim_line_shown() const;
    // controller が鍵の列の後で窓に頼む要求（閉じる・操作）が立っているか（#1569 の M2）。
    [[nodiscard]] bool window_request_pending() const noexcept;
    [[nodiscard]] std::optional<core::ExLineRequest>
    landing_line(const core::ExResult &result) const;
    [[nodiscard]] bool ran_ex_request(const core::ExResult &result);
    void apply_unsaved_ex(const core::ExResult &result);
    // `:set filetype=` と `:set filetype?` の写し先（ADR 0154 の決定 4）。どちらも今の言語を
    // `filetype=<名前>` の 1 行で知らせる。
    void answer_language(const core::ExLanguageRequest &request);
    [[nodiscard]] bool answer_current_value(const core::ExResult &result);
    void answer_syntax(const core::ExSyntaxRequest &request);
    void answer_format(const core::ExFormatRequest &request);
    void answer_clipboard(core::ExClipboardRequest request);
    // `:nmap` 系の要求を設定へ写して保存する（ADR 0176 の決定 6）。断りは 1 行の知らせ。
    void run_map_request(const core::ExMapRequest &request);
    // Ex のタブの命令の写し先（ADR 0057 の決定 5・6）。命令が増えたら switch が落ちる（CPP-002）。
    void run_tab_request(const core::ExTabRequest &request);
    // `:tabnext` `:tabprevious` `:tabfirst` `:tablast` とバッファの同じ命令（#2191）。行き先は
    // gt / gT と同じ tab_destination の 1 本（first は `:1tabnext`、last は本数の `:tabnext`）。
    void switch_tab_by(const core::ExTabRequest &request);
    // `:tabnew` `:tabedit` `:enew`（#2191 の決め 1）。名前があれば解いて開く（無い名前は
    // その名前の空の文書・#2251・ほかの失敗は 1 行の知らせ）、無ければ NewTab。
    void open_ex_tab(const std::optional<core::FilePath> &path);
    // `:tabonly[!]`（#2191）。今のタブのほかを右から閉じる。`!` が無ければ未保存のタブは残し、
    // 残したら Vim の E37 で知らせる（Vim の文書: 変更のあるタブは閉じない）。
    void close_other_tabs(bool forced);
    // `:tabmove`（#2191）。行き先は tab_moved_to、帯の外と読めない引数は E475。
    void move_active_tab(const core::ExTabRequest &request);
    // `:bdelete[!]`（#2191 の決め 3）。未保存なら E89 で断り、
    // 最後の 1 本は無題の新しいタブに替える。
    void delete_active_buffer(bool forced);
    // 通常モードの「行: 」の写し先（ADR 0174 の決定 3）。`:N` と同じ engine の着地（ADR 0022 の
    // 追補・Issue #847 / #2048）。
    void jump_to_line(const core::ExLineRequest &request);
    // Ex の窓の命令（ADR 0148 の決定 5 と #2191 の追補）。path は `:sp {file}` などのファイル。
    void run_window_command(core::ExWindowCommand command,
                            const std::optional<core::FilePath> &path);
    // `:sp` `:vs` `:new` `:vne` と `Ctrl-w n`（#2191）。分けてから、path があれば操作中の枠で開き、
    // fresh なら無題の新しいタブを出す（どちらも open_ex_tab の 1 本）。既に 2 枠なら SplitPane の
    // 知らせだけで、開かない（Nib は 2 枠まで）。
    void split_pane_with(core::SplitLayout layout, const std::optional<core::FilePath> &path,
                         bool fresh);
    // 分ける前に、開けないと分かる名前（フォルダ・無くて空の文書も作れない名前）を 1 行で断る
    // （枠だけが残らない・#2251）。
    [[nodiscard]] bool refused_before_split(const core::FilePath &path);
    // `Ctrl-w x`（#2191）。2 つの枠の中身を入れ替え、操作中の枠の側は変えない（枠を移ってから側
    // だけを戻す）。1 枠とプレビューの枠では何もしない。
    void exchange_panes();
    // Ex のファイル命令も Ctrl+P と同じ面へ渡す（ADR 0064）。
    // 断りの知らせを立てて OS の警告音を 1 回鳴らす。鳴らすかを決める唯一の口で、呼ぶのは入力行の
    // 確定とファイル操作の失敗だけ。鍵の失敗と情報の知らせは with_command_message（ADR 0153）。
    void reject(core::DisplayText message);
    void run_palette_request(const core::ExPaletteRequest &request);
    // GUI と Ex の保存は同じ処理で、失敗の表示だけが入口ごとに違う（ADR 0066）。
    [[nodiscard]] std::expected<void, FileFailure> save_document(const SaveDocument &intent);
    // 見ている文書を書いてよいか。誤りのある `.nibrc` を先に断り（`:w!` でも書かない・上書きを
    // 選んでも書けないので外の変更は聞かない・D143・#2472）、次に外の変更を確かめる。
    [[nodiscard]] bool may_save(const SaveDocument &intent);
    // 保存の前の確かめ（ADR 0202 の決定 6）。保存の入口（accept(SaveDocument) と write_ex_path）が
    // save_document の前に通す 1
    // か所。書いてよければ真、外の変更か消えたファイルの問いを立てたら偽。
    [[nodiscard]] bool guarded_save(const SaveDocument &intent);
    // 外の様子を確かめる保存か（今の文書のファイルへ書き、問いの答えでも `:w!` でもない）。
    [[nodiscard]] bool checks_outside(const SaveDocument &intent) const;
    // まだ 1 度も書いていない文書の最初の保存の確かめ（#2251）。外で先に出来ていたら聞いて偽。
    [[nodiscard]] bool guarded_first_write(const SaveDocument &intent);
    // 印が違ったときの中身の比べ（決定 6）。同じなら印を新しくして真、違えば偽（問いは
    // guarded_save が立てる）。
    [[nodiscard]] bool agreed_on_disk(const core::FilePath &path, FileStamp stamp);
    // 問いを立てる 1 か所（立てた文書と止めた保存を運ぶ・再生を打ち切る・#2166 のレビュー m1）。
    void ask_outside(OutsideChange change, const SaveDocument &intent);
    // 問いの答えが別のタブに届いたら 1 行知らせて真（何もしない・m1）。
    [[nodiscard]] bool answers_other_tab(const std::optional<AutosaveId> &answering);
    // ディスクの本文が保存時点（か開いた時点）の本文と文字コードと同じか（決定 4 の比べ方）。
    [[nodiscard]] bool same_as_saved(const OpenedDocument &disk) const;
    // 印が違った後に比べるディスクの本文（読めない・比べない大きさなら値なし）。比べるのは
    // detail::matches_saved で、アクティブと脇の束が共用する（#2202）。
    [[nodiscard]] std::optional<OpenedDocument> compared_disk(const core::FilePath &path,
                                                              FileStamp stamp);
    // 読みの port で呼んだスレッドに揃う読み（ADR 0159）。裏へ回る大きなファイルは頼みを取り消して
    // 値なし。
    [[nodiscard]] std::optional<std::expected<OpenedDocument, FileFailure>>
    read_now(const core::FilePath &path);
    // 読んだ本文を 1 回の編集で当てて、文書を読み直した値にする（決定 5）。普通に開いたときと同じ
    // 仕上げ（guessed_unit_of と巨大な行の問い）もここで付ける（追補 6・#2537）。
    void reload_from(OpenedDocument opened, DisplayInquiryCause cause);
    // 読み直せなかった後始末（書いていない文書なら空に戻す・ほかは失敗の箱）。
    void fail_reload(const core::FilePath &path, FileFailure failure, bool answering);
    // まだ 1 度も書いていない文書の `:e!`（#2251）。空に戻し、書いていないままにする。
    void empty_unwritten(const core::FilePath &path);
    // ---- 外の変更に気付く（ADR 0202 の段 2・EditorControllerOutsideChecks.cpp）
    // `:checktime` と F1 の操作「外の変更を確かめる」（決定 8）。窓が前面に戻った合図と同じ確かめ。
    void accept(const CheckOutsideChanges &);
    // 読み込み済みのタブ（アクティブと脇の束）のうちパスと印のある物を 1 つの要求にして裏で印を
    // 読ませる（決定 3）。頼める物が無ければ前の確かめも使わない。
    void request_outside_check();
    // WorkCompleted の道で印の答えを引く（今の確かめの券の物だけ・頼んでいなければ呼ばない）。
    void collect_outside_checks();
    // 1 つのタブの印の答えを disk_verdict の 1 本で裁く。asked は頼んだ時点の文書の印で、文書の印が
    // それと違えば（間に自分の保存が通った）捨てる。
    void judge_outside(const FileStampAnswer &answer, FileStamp asked);
    void judge_outside_batch(const OutsideCheck &check, const FileStampBatch &batch);
    // アクティブな文書が unverified なら中身の比べの読みを裏で 1 つ頼む（決定 4。歩きの間・頼んで
    // いる間は頼まない）。意図の出口（follow_reads）で呼ぶ 1 か所で、切り替えた先も ここで読む。
    void request_outside_read();
    // 読みの port の結果のうち、外の変更の比べの券の物を受け取る（真なら受け取った）。
    [[nodiscard]] bool took_outside_outcome(DocumentReadOutcome &outcome);
    // 届いた比べの読みを採る（reads_held の間は留める）。閉じたタブの読みは取り消す。
    void settle_outside_reads();
    void settle_outside_read(const OutsideRead &read,
                             std::expected<OpenedDocument, FileFailure> document);
    // 読めなかった比べの読みの裁き（無い → missing・大きすぎる → diverged・ほかは分からない）。
    void settle_outside_failure(AutosaveId tab, FileFailure failure);
    // 閉じたタブ（all なら全部）の比べの読みを取り消す。
    void cancel_outside_reads(bool all);
    void drop_outside_read(std::uint64_t ticket);
    // 退避番号 tab の文書（アクティブか読み込み済みの脇の束）。閉じた・まだ読んでいない文書は
    // nullptr。
    [[nodiscard]] const Document *outside_document(AutosaveId tab) const;
    // 退避番号 tab の文書の印と外の様子を置く（アクティブは with_document・脇は
    // with_parked_disk）。
    void mark_disk(AutosaveId tab, std::optional<FileStamp> stamp, DiskState disk);
    // アクティブのときだけ 1 行知らせる（脇のタブの様子は帯の印で見せる）。
    void tell_outside(AutosaveId tab, core::UiMessage message);
    // ---- すべてのタブを書く（#2202・ADR 0056 の 2026-12-08
    // の追補・EditorControllerWriteTabs.cpp） F1
    // の操作「すべて保存」と、見ているタブの問いの答えの後の続き。Ex の `:wa` の族も write_tabs
    // の同じ 1 本を通る。
    void accept(const SaveEveryTab &intent);
    // 見ているタブの外の変更の確かめを先に通し（問いを立てたら何も書かずに偽）、帯の順に名前の
    // ある未保存のタブを書く。書けないタブがあっても残りを書き、最後に 1 行知らせる。quit なら
    // 残りが無いときだけ窓を閉じる。真なら未保存のタブが 1 つも残っていない。
    [[nodiscard]] bool write_tabs(const SaveEveryTab &intent);
    // 見ているタブの問いを立てたか（立てたら続き rest を添えてある）。
    [[nodiscard]] bool asked_about_active(const SaveEveryTab &intent);
    // 帯の順に全部のタブを書いて 1 行知らせる（見ているタブの確かめは済んでいる）。
    void write_every_tab(const SaveEveryTab &intent);
    // 書かずに残したタブ（理由と名前・名前は無題なら帯の 1 始まりの番号）。文にするのは
    // tab_miss_line の 1 か所で、来た道で形が変わる（`:wa` は Vim の報せ・操作は ui_text の文）。
    using TabMiss = std::pair<TabMissReason, std::string>;
    // 知らせの材料（名前の前・名前・名前の後ろ）。名前は named_line が 1 行に収まるよう切る。
    using TabMissLine = std::tuple<std::string, std::string, std::string>;
    // 帯の位置 1 つ。真は書いた、偽は書く物が無い（保存済み・まだ読んでいない）。answered
    // は見ているタブが問いの答えで片付いた後（書き直さず、未保存なら答えの道の理由で残す）。
    [[nodiscard]] std::expected<bool, TabMiss> write_tab_at(std::size_t position, bool answered);
    [[nodiscard]] std::expected<bool, TabMiss> write_active_tab(std::size_t position,
                                                                bool answered);
    [[nodiscard]] std::expected<bool, TabMiss> write_parked_tab(std::size_t position);
    // 書く直前の外の変更の確かめ（guarded_save と同じ判定・ADR 0202 の決定 6）。見ているタブも脇の
    // タブも自分の番で通す（別の綴りの同じファイルを先に書いた後に黙って上書きしない・#2202 の
    // レビュー）。問いは立てず状態も変えない。書いてよければ値なし。
    [[nodiscard]] std::optional<TabMissReason> outside_change_now(const Document &document,
                                                                  const core::TextBuffer &text,
                                                                  const core::EditHistory &history,
                                                                  const core::FilePath &path);
    [[nodiscard]] TabMissLine tab_miss_line(const TabMiss &miss, bool vim_messages) const;
    void tell_tabs_written(const SaveEveryTab &intent, std::size_t written, std::size_t left,
                           const std::optional<TabMiss> &first_miss);
    [[nodiscard]] bool write_ex_document(const core::ExDocumentRequest &request);
    [[nodiscard]] bool write_ex_path(const core::FilePath &path,
                                     const core::ExDocumentRequest &request);
    [[nodiscard]] bool refuse_modified_quit();
    [[nodiscard]] bool refuse_unsaved_tabs();
    void quit_window(WindowQuit quit);
    [[nodiscard]] bool document_request_closes(const core::ExDocumentRequest &request);
    void run_document_request(const core::ExDocumentRequest &request);
    // `ZZ` `ZQ`（#2190）。Ex の `:x` `:q!` と同じ run_document_request へ流す。
    void perform(const core::VimDocumentCommand &effect);
    // `Ctrl-G` `ga`（#2193 の段 2）。知らせを作るのは Ex と同じ run_view_request。
    void perform(const core::VimViewCommand &effect);
    // 窓の要求を立て得る命令の後で、再生を打ち切るか（断った・再生の中で窓の要求を立てた・#1569）。
    [[nodiscard]] bool request_cuts_replay(std::size_t refusals, bool requested) const;
    // 印刷（ADR 0177 の決定 1・2・7）。PrintPort を呼ぶのはこの意図の 1 か所だけで、`:hardcopy` も
    // 同じ道へ渡す。取り消しは黙り、失敗と大きすぎる本文は 1 行知らせる（鳴らさない）。
    void accept(const PrintDocument &);
    void run_print_request(core::ExPrintRequest request);
    // アクティブな文書の表示値。frame と一覧の候補が同じ 1 本を使う。
    [[nodiscard]] DocumentView active_document_view() const;
    [[nodiscard]] std::optional<core::InputLineView> command_line_view() const;
    // 見えている設定（ADR 0150 の決定 4）。焦点の候補の命令を evaluate_ex で評価した配色と字の
    // 大きさと字体を保存した設定に重ねた値で、保存はしない（2026-12-01 の追補の決定 1）。焦点が
    // 無い・評価できなければ保存した設定。delivery と frame はこれを読み、保存と Ex
    // の評価の比較元は state_.settings() のまま。
    [[nodiscard]] core::EditorSettings shown_settings() const;
    // 焦点の候補が見せる設定（shown_settings の重ねた値）。見せる候補が無ければ値なし。文字組みの
    // 問い（visible_lines・visual_view）と字の大きさの口がこれを借りる（追補の決定 2）。値は
    // refresh_preview が意図の出口と frame の入口で 1 回だけ作る覚え（R19 の R2）。
    [[nodiscard]] const std::optional<core::EditorSettings> &previewed_settings() const noexcept;
    // 覚えを焦点の候補・保存した設定・字体の一覧に合わせる（鍵が同じなら何もしない）。
    void refresh_preview();
    // 焦点の候補の命令から見せる設定を作る（評価できない命令は値なし）。字の大きさと字体は font
    // （焦点が生成した字の値の候補か）のときだけ重ねる。
    [[nodiscard]] std::optional<core::EditorSettings> computed_preview(const std::string &focused,
                                                                       bool font) const;
    // frame の知らせ（ADR 0062 の決定 17）。状態の知らせが先で、無ければ面が開いていて今の券が
    // 打ち切られたときの 1 行。判断はここだけ（ARC-001）。
    [[nodiscard]] std::optional<core::DisplayText> command_message() const;
    [[nodiscard]] bool persist_settings(core::EditorSettings settings);
    // 設定を状態に置いて後ろの同期（エクスプローラー・ミニマップ・map の表・追従）を通す 1 本。
    // persist_settings が書いた後と、設定の面の切り替え（保存しない）が共用する。
    void adopt_settings(core::EditorSettings settings);
    // 設定を port に書く 1 本（persist_settings と設定の面の閉じが共用）。失敗は状態に置いて偽、
    // 成功は失敗を消して真。状態の設定は変えない。
    [[nodiscard]] bool write_settings(const core::EditorSettings &settings);
    // 設定が変わった後の追従と clamp の頼み（順は定義のコメント・#1432）。
    void follow_after_settings(bool reshaped);
    // Vim が窓を決め直す option（`scrolloff` `wrap` `relativenumber` `hlsearch`）を置いた時点の
    // キャレットで追従を頼み、印を立てる（#1432・#1524）。
    void follow_window_setting();
    [[nodiscard]] bool placed_ex_values(const core::ExResult &result);
    void retabbed_width(const std::optional<core::ExLinesRequest> &lines);
    // IME の 3 つ（ADR 0014 の決定 3）。ComposeText と CancelComposition は本文にも履歴にも
    // 触らず、CommitText だけが既存の 1 本（replace / vim_step）を通って本文に入る。
    void accept(const ComposeText &intent);
    void accept(const CommitText &intent);
    void accept(const CancelComposition &);
    // F5 の日時の挿入（ADR 0175 の決定 3）。時刻はここだけで ClockPort から読む（決定 4）。入力行・
    // 通常モード・Vim INSERT は IME の確定と同じ道で入れ、Vim のほかのモードは 1 行知らせる。
    void accept(const InsertDateTime &);
    // Emmet の省略記法の展開（#2138・ADR 0201 の決定 4〜7）。キャレットの左の省略記法を core の
    // emmet_expanded の 1 本で展開し、1 回の編集で置き換えて最初の跳び先へキャレットを置く。対象は
    // 通常モードと Vim の INSERT（F1 の一覧から選ぶ貼り付けと同じく engine を通さない）。
    void accept(const ExpandAbbreviation &intent);
    // Emmet で包む（#2473・ADR 0201 の 2026-12-25 の追補）。包めるなら入力行「包む省略記法: 」を開
    // き、包めなければ 1 行知らせる。
    void accept(const WrapAbbreviation &);
    // 行コメントの切り替え（#2150・ADR 0165 の追補
    // A3・A4）。通常モードのキャレットの行か選択の掛かる行 に core の comment_line_edits の 1
    // 本を当て、矩形の編集と同じく 1 回の置き換えに畳む（undo 1 回）。
    // 選択は同じ行を選んだまま。記号の無い言語は 1 行知らせる。Vim のモードでは何もしない（`gc`）。
    void accept(const ToggleComment &);
    // 選んだ文字をマウスで掴んで動かす（#2186 の段 1・採用案 docs/design/2026-12-10-drag-selected-
    // text.md）。掴みは通常モードの選択だけで、状態は text_drag_ の 1 つ。落とす編集は core の
    // text_dropped の 1 本で、行コメントと同じ apply_edits_per_piece で 1 つの undo の単位に畳む。
    void accept(const HoldText &intent);
    void accept(const DragText &intent);
    void accept(const DropText &intent);
    void accept(const CancelTextDrag &);
    // 押した点で文字を掴めるか（機能・モード・変換・格子・全面プレビュー・巨大な行の窓・点が選択の
    // 上か）。掴めるなら押した点のキャレット。
    [[nodiscard]] std::optional<core::TextCaret> grabbing_caret(const PointText &pointed);
    // 掴んだときの文書・本文・選択のままか（変わった掴みは落とさない）。
    [[nodiscard]] bool text_drag_current() const;
    // 落とす位置（操作中の枠の上で、巨大な行の窓でないときだけ）。
    [[nodiscard]] std::optional<core::TextCaret>
    drop_caret(const std::optional<PointText> &pointed);
    // 掴んだ文字を落とす（DropText の dragging の段）。
    void drop_grabbed(const TextDrag &drag, const std::optional<PointText> &pointed,
                      core::TextDropKind kind);
    // frame の印の欄（掴んで操作中の枠の上にあるときだけ）。
    [[nodiscard]] std::optional<TextDropView> shown_text_drop() const;
    // 字下げを空白にする・Tab にする（#2231・EditorControllerRetab.cpp）。作り直しは core の
    // indent_reform_edits の 1 本で、変わる行の字下げだけを 1 回の編集（undo 1 単位）で置き換える。
    // 変わる行が無ければ本文に触れず 1 行知らせる。
    void accept(const RetabIndent &intent);
    // 作り直す行（選択の掛かる行・無ければ文書の全部）と、Tab にするときの字下げの幅。
    [[nodiscard]] std::pair<core::LineNumber, core::LineNumber> retab_lines() const;
    [[nodiscard]] std::size_t retab_shift_columns() const noexcept;
    // 通常モードの Tab / Shift+Tab（#2250・EditorControllerIndent.cpp）。形は VS Code の
    // TabOperation と ShiftCommand（core の OrdinaryIndent の純関数）で、値は vim_indent() の 1
    // 本。 変換中と格子表示では今までどおり Tab の 1 文字を入れる。
    void accept(const ShiftIndent &intent);
    // 今までの Tab と Backspace のままにするか（変換中・格子表示）。
    [[nodiscard]] bool keeps_plain_indent_keys() const noexcept;
    // Tab の鍵が次の字下げの位置まで入れる（選択なし・1 行の中の選択）。
    void type_indent_tab();
    // Tab / Shift+Tab が選んだ行（選択なしの Shift+Tab はキャレットの行）を 1 段動かす。
    void shift_selected_lines(core::IndentShift shift);
    // 通常モードの Backspace が「空白で字下げ」のとき行頭の字下げの中で消す区間（#2250・VS Code の
    // useTabStops）。当たらなければ値なし（今までの 1 文字消し）。
    [[nodiscard]] std::optional<core::OffsetRange> indent_erase_range() const;
    // エクスプローラーへの登録の 2 つの操作（ADR 0178 の決定 3）。ShellRegistrationPort を呼ぶのは
    // ここだけで（決定 4）、結果は鳴らさない 1 行の知らせにする。
    void accept(const RegisterShell &);
    void accept(const UnregisterShell &);
    // 登録の結果の 1 行（鳴らさない）。
    void show_shell_notice(const std::string &text);
    // その操作が製品の形で効くか。効かなければ書かずに 1 行知らせて偽（ADR 0178 の追補 #1809）。
    [[nodiscard]] bool shell_operation_distributed(core::EditorOperation operation);
    // バージョン情報（施主決定 D90）。core::app_about_line の 1 行を知らせにするだけで、port を
    // 呼ばない（ページを開かない・通信しない）。
    void accept(const ShowVersion &);

    // ----------------------------------------------------------------
    // 右クリックのメニュー（#1051） EditorControllerContextMenu.cpp の群だけが読み書きする（ADR
    // 0078 の追補）。
    void accept(const OpenContextMenu &intent);
    void accept(const PointContextMenu &intent);
    void accept(const StepContextMenu &intent);
    void accept(const ChooseContextMenu &intent);
    void accept(const CloseContextMenu &);
    // 入口の 1 か所（apply）。メニューが開いていて、意図がメニューの意図でも使う人の操作でない意図
    // でもなければ、写す前に閉じる（ホイール・タブ・モードの切り替え…）。
    void close_context_menu_before(const EditorIntent &intent);
    // 開いた所の種類（全面プレビュー・通常モード・Vim の INSERT / NORMAL / VISUAL）。
    [[nodiscard]] core::ContextMenuMode context_menu_mode() const noexcept;
    // 通常モードの右クリックが選択の外なら、開く前にキャレットをそこへ置く（D82）。
    void place_caret_for_menu(const PointText &pointed);
    // 点の本文の位置（accept(PointText) と共通の 1 本）。解けなければ layout の失敗を置いて無し。
    [[nodiscard]] std::optional<core::TextCaret> pointed_caret(const PointText &intent);
    // 選んだ行を実行する。Vim の NORMAL と VISUAL は表の Vim の鍵の列を engine に流す。
    void run_context_menu_row(const core::ContextMenuItem &item, core::ContextMenuMode mode);
    // メニューと F1 の一覧の実行の 1 本。keys が空なら operation_request、あれば待ちを捨てて流す。
    void run_operation_keys(core::EditorOperation operation, std::string_view keys);
    // 鍵の記法の列を、待ちを捨ててから流す（上の 1 本と、Windows の側に合わせた Tab の字下げ）。
    void run_vim_notation(std::string_view keys);
    // タブの右クリックのメニュー（#1790）。開く・選んだ行の実行・帯が変わったら閉じる。
    void accept(const OpenTabMenu &intent);
    void accept(const CopyTabName &intent);
    void accept(const RevealTab &);
    // 退避番号 tab のタブに当てる（開いてから帯が変われば出口の settle_context_menu が閉じている
    // ので、番号は帯にある）。
    void run_tab_menu_row(core::EditorOperation operation, AutosaveId tab);
    // 選んだ行を種類ごとの道で実行する（メニューは閉じた後）。
    void run_chosen_row(const ContextMenuOpen &menu, std::size_t row);
    // タブの項目の実行（帯の位置 tab のタブに当てる・表 tab_menu_runner が引く）。
    void reveal_tab_at(std::size_t tab);
    void copy_tab_path_at(std::size_t tab);
    void copy_tab_file_name_at(std::size_t tab);
    void copy_tab_name_at(std::size_t tab, TabNamePart part);
    void save_tab_at(std::size_t tab);
    void save_tab_as_at(std::size_t tab);
    void save_all_at(std::size_t tab);
    void close_tab_at(std::size_t tab);
    void close_tabs_beside_at(std::size_t tab);
    void close_tabs_right_at(std::size_t tab);
    // 切り替えてから operation_request を立てる（保存と名前を付けて保存）。切り替えが成らなければ
    // 何もしない。
    void run_on_tab(std::size_t tab, core::EditorOperation operation);
    using TabMenuRunner = void (EditorController::*)(std::size_t);
    [[nodiscard]] static TabMenuRunner tab_menu_runner(core::EditorOperation operation) noexcept;
    // 意図の出口で、タブのメニューの帯が開いたときと違っていれば閉じる（合図で読みが外れた など）。
    void settle_context_menu();
    // エクスプローラーで場所を開く頼みの失敗を受け取り、最後の 1 つを知らせる。頼んでいなければ
    // port を呼ばない。
    void collect_reveals();
    // F1 の一覧から選んだ操作。Vim の NORMAL / VISUAL の 5 つはメニューと同じ Vim の鍵の列。
    void run_listed_operation(core::EditorOperation operation);
    [[nodiscard]] std::optional<ContextMenuView> context_menu_view() const;

    // ---------------------------------------------------------------- 補完の面（ADR 0190 / 0169）
    // EditorControllerCompletion.cpp の群だけが読み書きする。
    void accept(const OpenCompletion &);
    void accept(const StepCompletion &intent);
    void accept(const ChooseCompletion &intent);
    void accept(const CloseCompletion &);
    void accept(const ScrollCompletion &intent);
    // 入口の 1 か所（apply）。面が開いていて、開いたまま受ける意図でなければ、写す前に閉じる。
    void close_completion_before(const EditorIntent &intent);
    // 出口の 1 か所（apply）。成り立たなくなった面を閉じ、届いた答えを足し、打った分で絞り直す。
    void settle_completion();
    // 使う人が打った文字が本文に入った後の入口（#1962・#2419 で名前を改めた）。通常モードの
    // InsertText と Vim の INSERT の 1 文字（typed_vim_character）の両方がここを通る。閉じタグ
    // （ADR 0209 の決定 3）→ 言語サーバー（補完の面と引数の情報）の順で、「言語サーバーが起きて
    // いる」の真偽はこの中で閉じタグの後に見る（ADR 0190 の決定 10）。typed は今打った文字。
    void typed_character(std::string_view typed);
    // 閉じタグの段（#2128 の段 3・4・EditorControllerClosingTag.cpp）。打った字がちょうど `>` か
    // `/` の 1 字のときだけ core::closing_tag_for に問い、答えを本文に入れる（通常モードは 1 回の
    // 置き換え・Vim の INSERT は vim_closing_tag の鍵の列）。`</` の名前を補ったら真（その打鍵の
    // `/` は言語サーバーへ渡さない）。
    bool completed_closing_tag(std::string_view typed);
    // 閉じタグが働き得る文書か（言語が HTML・PHP・XML でスイッチ closetag がオン・#2128 の段 4）。
    // Vim の打った鍵を見張るか（typed_watch_）を決める安い読みで、字句器も窓も読まない。
    [[nodiscard]] bool closing_tag_watched() const noexcept;
    // 閉じタグを Vim の INSERT へ鍵の列（core::closing_tag_vim_keys）として流し、録画中なら同じ
    // 列を打った字として録る（D181・採用案 §4.1 の案 A）。流す鍵の出どころは mapped で、表を引き
    // 直さず（deliver_vim_key）、打った鍵の見張り（watched_vim_key）にも掛からない。
    void vim_closing_tag(const core::ClosingTagInsert &tag);
    // キャレットの周り（手前の窓・窓の頭の字句の状態・後ろ）を切り出して core::closing_tag_for に
    // 問うた答え。typed は今打った `>` か `/`。安い断り（巨大な行・core::closing_tag_possible）の後
    // だけ字句器を通す。
    [[nodiscard]] std::optional<core::ClosingTagInsert>
    closing_tag_at_caret(std::string_view typed) const;
    // `triggerCharacters` の 1 つを打ち終えたら開く（通常モードと Vim の INSERT・#1962）。呼ぶのは
    // 言語サーバーが running のときだけ（typed_character の 1 か所）。
    void open_triggered_completion(std::string_view typed);
    // 名前の打ち始め（語の頭から core::quick_suggest_threshold 字目）で開く（ADR 0200 の決定 7・
    // 段 2・#2257）。呼ぶのは typed_character の 1 か所で、面が無く trigger でも開かなかった
    // ときだけ。スイッチ（通常モードは quicksuggest・Vim の INSERT は quicksuggestvim）・IME
    // の確定・ 語の字・コメントと文字列の中を見て、要求を語ごとに 1 通出す。
    void open_word_start_completion(std::string_view typed);
    // 位置 at の字がコメントか文字列の中か（字句器の役割・構文の色の表と同じ判定）。字句器の無い
    // 言語・`:syntax off`・巨大な行は偽。行頭の字句の状態は操作中の枠の構文の覚えの写しから続け、
    // 覚えを書き換えない（#2257）。
    [[nodiscard]] bool quiet_for_suggest(core::Offset at) const;
    // 行頭の字句の状態（quiet_for_suggest と markup_place の 1
    // 本）。字句器の無い言語と巨大な行は 値なし。
    [[nodiscard]] std::optional<core::LexState> line_lex_begin(core::Language language,
                                                               core::LineNumber line) const;
    // キャレットの所の字句の場所（Tab の Emmet・#2366・閉じタグと共用の名前・#2128）。行頭から
    // キャレットまでを字句器へ 1 回通す（core::markup_place）。字句器の無い言語は text（巨大な行
    // は呼ぶ前に断る）。
    [[nodiscard]] core::MarkupPlace markup_place() const;
    // Vue・Svelte の文書のキャレットの所（`<script>` `<style>` の中か・#2321 の段 2f）。
    [[nodiscard]] core::MarkupPlace markup_section_place() const;
    // 打ち始めの面で、候補が打った語と同じ綴りの 1 つだけになったか（出さない・#2257）。
    // 答えを待たないなら閉じ（lives）、isIncomplete の出し直しを待つ間は隠す（shows）。
    [[nodiscard]] bool spelled_out(const CompletionSession &session) const;
    // 面を持ち続けるか（出す行か待つ答えがあり、待たずに spelled_out でない）。spelled_out の結果を
    // session.spelled に置く。開く所と出口の 1 本ずつが読む。
    [[nodiscard]] bool lives(CompletionSession &session) const;
    // 面を描いて鍵を受けるか（出す行があり、engine の外の打ち始めの面が spelled で隠れていない）。
    // completion_ の読みの has_rows の代わりにこれを読む。確保しない（noexcept の問いから読む）。
    [[nodiscard]] static bool shows(const CompletionSession &session) noexcept;
    // 面を開く 1 か所。opening が trigger なら trigger はその文字。
    void start_completion(CompletionOpening opening, std::optional<std::string_view> trigger);
    // 面を開ける状態か。triggered は打鍵で自動に開く面（Vim の INSERT で開けるのはこれだけ・
    // #1962）。
    [[nodiscard]] bool completion_startable(bool triggered) const;
    [[nodiscard]] bool completion_holds(const CompletionSession &session) const;
    void refresh_completion(CompletionSession &session);
    [[nodiscard]] bool take_completion_answer(CompletionSession &session);
    void merge_completion_answer(CompletionSession &session,
                                 const core::LspCompletionList &list) const;
    // キャレットの直前の語の頭（接頭辞の始まり・本文の語は集めない）。
    [[nodiscard]] core::Offset completion_word_start() const;
    // row 番目の候補を確定したときの編集（置き換える範囲と入れる平文）。
    [[nodiscard]] std::pair<core::OffsetRange, std::string>
    completion_edit(const CompletionSession &session, std::size_t row) const;
    // 面を閉じる 1 か所（待っている要求の取り消しと、届いていた補完の答えの消去）。
    void close_completion();
    void forget_completion_answer();
    [[nodiscard]] core::OffsetRange completion_range(core::Offset origin,
                                                     const core::CompletionEntry &entry) const;
    [[nodiscard]] std::optional<CompletionView> completion_view() const;
    // いま Tab を押したら確定する面の行（shown の中の位置・ADR 0200 の決定 1・#2137）。通常モードは
    // 選んでいる行（選んでいない自動の面と手で開いた面は先頭）、Vim の INSERT の engine
    // の外の自動の 面は選んでいればその行・選んでいなければ engine
    // の語に直せるいちばん上の行。面が見えていない・ Vim の engine の補完の中（手で開いた面・Ctrl-n
    // で移った面）は値なし。Tab の確定と ゴーストが読む 1 本。
    [[nodiscard]] std::optional<std::size_t> completion_tab_row() const;
    // Tab の行 row（completion_tab_row の値）の確定の編集（置き換える範囲と入れる平文）。Vim の
    // 自動の面は engine の語（語の頭からキャレットまでを置き換える）。確定が何も入れない（engine の
    // 語に直せない）なら値なし。
    [[nodiscard]] std::optional<std::pair<core::OffsetRange, std::string>>
    completion_tab_edit(std::size_t row) const;
    // frame のゴーストテキスト（ADR 0200 の決定 1〜3・#2137）。出さない条件の分岐はこの 1 本。
    [[nodiscard]] std::optional<GhostText> shown_ghost(const EditorFrame &frame) const;
    [[nodiscard]] bool replaces_before_origin(const CompletionSession &session, std::size_t row,
                                              std::string_view inserted) const;
    [[nodiscard]] std::optional<std::size_t> auto_tab_row(const CompletionSession &session) const;
    // Vim の INSERT の補完（#1845・ADR 0169 の決定 3）。engine が形を持ち、controller は補完を
    // 始める鍵の直前に候補の写しを置き（offer）、鍵の後に engine の状態を面へ写す（follow）。
    void offer_vim_completion(const core::VimKey &key);
    // 自動で開いた面が出ている間の Ctrl-n / Ctrl-p で、面の候補を engine の写しにする（#1962）。
    // 写せる候補が無ければ偽（呼ぶ側は ADR 0169 の本文の語の道へ落ちる）。
    [[nodiscard]] bool offer_auto_vim_completion();
    // 自動で開いた面に出ている行ごとの、engine の語に直した候補（直せない行は空・#1962）。
    [[nodiscard]] std::vector<std::optional<core::CompletionEntry>> auto_vim_rows() const;
    // 自動で開いた面の「要求を出したときの語の頭からキャレットまで」の LSP の範囲（行ごとに作らず、
    // 1 回作って auto_vim_text に渡す）。
    [[nodiscard]] std::optional<core::LspRange>
    auto_vim_span(const CompletionSession &session) const;
    // 自動で開いた面の index 番目の行を engine の語に直した平文（auto_vim_rows の 1
    // 行分の字・候補を 写さない）。typed は auto_vim_span の値。直せなければ値なし。
    [[nodiscard]] std::optional<std::string>
    auto_vim_text(const std::optional<core::LspRange> &typed, const CompletionSession &session,
                  std::size_t index) const;
    // 打鍵で自動に開いた面が出ている間の engine へ流す鍵（step_vim から・#1971）。engine の補完へ
    // 移った面は、補完の鍵でない鍵の前に確定してマクロに語を積み、Ctrl-y は確定して閉じる。補完の
    // 鍵はマクロに積まない。
    [[nodiscard]] std::optional<core::VimRepeatFailure> triggered_step_vim(const core::VimKey &key);
    // 打鍵で自動に開いた面が Ctrl-n から engine の補完へ移って開いているか（#1971）。
    [[nodiscard]] bool triggered_in_engine() const noexcept;
    // 打鍵で自動に開いた面の補完の鍵（Ctrl-n Ctrl-p Ctrl-e）か。マクロの録画に積まず、確定した
    // 語を打った本文として積む（#1971・D109）。
    [[nodiscard]] bool triggered_completion_key(const core::VimKey &key) const noexcept;
    // 自動で開いた面の Enter と Tab（#1971）。確定したら真（鍵は Vim に渡さない）。
    [[nodiscard]] bool triggered_confirm_took(const core::VimKey &key);
    [[nodiscard]] bool engine_confirm_took(bool tab);
    [[nodiscard]] bool auto_tab_took();
    // engine の外の面の Ctrl-y / Ctrl-e（↑↓ で選んでいれば Ctrl-y は確定・#2024）。
    [[nodiscard]] bool auto_closing_key_took(core::VimSpecialKey pressed);
    // engine の補完の中の ↑↓・PageUp / PageDown を Ctrl-n / Ctrl-p の歩にする（#2024）。
    void step_engine_completion(CompletionStep step);
    // 自動で開いた面（engine の外）の index 番目の候補を、Ctrl-n で engine へ移してから確定する。
    // index は自動の面の行の位置で、engine
    // の語に直せない候補なら面を閉じるだけ（偽・鍵を呑まない）。
    bool choose_auto_vim_row(std::size_t index);
    // engine の補完の index 番目の候補で確定する（面の行のクリックと同じ 1 歩）。resolved は
    // choose_auto_vim_row が語を本文に入れる前に resolve を済ませた行（#2270・段 R2・同じ JSON の
    // 候補にだけ使い、2 度は頼まない）。値なしなら、ここで engine の歩の前に頼む。
    void chosen_vim_row(std::size_t index, const std::optional<core::CompletionEntry> &resolved);
    // 打鍵で自動に開いた面の確定で入った語を、打った本文としてマクロの録画に積む（#1971）。
    void record_triggered_typed(std::optional<std::size_t> index);
    // 言語サーバーが起きている窓か打ったときの粒がオンの窓か閉じタグが働き得る文書で打った Vim の
    // 鍵（#1962・#1979・#2429）。accept(VimKeyPress)が「起きている」と粒と閉じタグの真偽の後ろで
    // だけ呼ぶ。自動で開いた面の鍵を先に読み、
    // 鍵を流した後に typed_vim_character。
    // emmet_leader は直前の打った鍵が Emmet の印を立てた Ctrl+Y だったか（#2321 の段 2c）。
    void typed_vim_key_with_language(const core::VimKey &key, bool emmet_leader);
    // 自動で開いた面が出ている間の Ctrl-y / Ctrl-e は面を閉じるだけで Vim に渡さない（真）。
    // 文字・Backspace・Ctrl-n / Ctrl-p・Esc 以外の鍵は面を閉じてから Vim に渡す（偽）。
    [[nodiscard]] bool auto_vim_completion_took(const core::VimKey &key);
    // deliver_vim_key が engine に流す鍵ごとに typed_insert_ を書き直す（typed_watch_ の間だけ）。
    void watched_vim_key(const core::VimKey &key);
    // 打った鍵を流し終えた後、最後に流した鍵が typed_insert_ の 1 文字で、それが流す前のキャレット
    // の直後にそのまま入ったなら、粒の通し番号を進め、language（言語サーバーが running）か
    // closing（閉じタグが働き得る・字が `>` か `/`）なら typed_character へ渡す。どれも無ければ
    // 本文を読まずに終わる。
    void typed_vim_character(bool language, bool closing);
    void follow_vim_completion();
    void choose_vim_completion(std::optional<std::size_t> row);
    void settle_vim_completion(CompletionSession &session);
    void merge_vim_completion_answer(CompletionSession &session,
                                     const core::LspCompletionList &list);
    [[nodiscard]] std::optional<core::LspRange>
    vim_completion_span(core::Offset origin, std::string_view original) const;
    [[nodiscard]] std::optional<std::string>
    vim_completion_text(const core::LspRange &typed, core::Offset origin,
                        const core::CompletionEntry &entry) const;
    // engine の語に直した候補（vim_completion_text の語・スニペットなら場所も語の中に写す）。
    [[nodiscard]] std::optional<core::CompletionEntry>
    vim_completion_entry(const core::LspRange &typed, core::Offset origin,
                         core::CompletionEntry entry) const;

    // -------------------------------------------
    // スニペットの穴埋め（#2258・EditorControllerSnippet） スイッチ snippets がオンで、Vim
    // のマクロを録っていないか（録画中は今までどおり平文）。
    [[nodiscard]] bool snippets_on() const noexcept;
    // 文書の位置 at の行の字下げ（行頭の空白と Tab）。
    [[nodiscard]] std::string indent_at(core::Offset at) const;
    // 字下げの 1 段の字（EditorState::vim_indent() の 1 本・Tab で字下げなら "\t"・空白なら
    // shiftwidth の数の空白）。スニペットの行頭の Tab を写す（#2264 のレビュー n1）。
    [[nodiscard]] std::string indent_step() const;
    // 印を外した平文 text と場所 stops を range に入れて穴埋めを始める（通常モードの補完の確定と
    // insert_snippet の 1 本）。
    void insert_placed_snippet(const core::OffsetRange &range, std::string_view text,
                               std::span<const core::LspSnippetStop> stops);
    // 字を入れた位置 at から数えた場所 stops で穴埋めを始め、最初の場所へ行く。場所が最後の場所だけ
    // なら状態を作らずにそこへ置くだけ。
    void begin_snippet(core::Offset at, std::span<const core::LspSnippetStop> stops);
    // 字を入れた位置 at から数えた場所 stops で穴埋めを始め、最初の場所に居ることにする（Emmet の
    // 展開・ADR 0201 の 2026-12-17 の追補）。キャレットは呼び出し元が最初の場所に置き、Vim の
    // INSERT の単位は切らない（`.` と undo を段 1 の展開と同じにする）。場所が 2 つ未満か
    // snippets_on() が偽なら何もしない。
    void enter_snippet(core::Offset at, std::span<const core::LspSnippetStop> stops);
    // index の場所へ行く（通常モードは既定の字を選ぶ・Vim の INSERT
    // はクリックと同じ道で頭に置く）。 最後の場所なら穴埋めを終える。場所が無ければ偽。
    [[nodiscard]] bool land_snippet_field(std::size_t index);
    // Tab / Shift+Tab を穴埋めが取るか（取ったら次・前の場所へ行って真）。面の確定（D110）の後・
    // 字下げと Tab の文字の前に読む 1 か所。
    [[nodiscard]] bool snippet_tab_took(core::IndentShift shift);
    // Vim の INSERT で打った鍵を穴埋めが取るか（Tab は次の場所・Esc は穴埋めを終えて engine へ）。
    // `map` の表の前に読む。
    [[nodiscard]] bool snippet_vim_key_took(const core::VimKey &key);
    // まだ触っていない場所で、engine へ字として届く鍵（`map` の待ちが解けた後の deliver_vim_key と
    // IME の確定）の前に既定の字を消す（#2258 のレビュー m1・m2）。Backspace と Del は消すだけで
    // 鍵を取って真、字と Enter は消してから engine へ渡すので偽。
    [[nodiscard]] bool snippet_field_cleared_before(const core::VimKey &key);
    // 既定の字を消してよい今の場所（まだ触っていない・キャレットが頭・engine が鍵を待っていない）。
    [[nodiscard]] std::optional<core::OffsetRange> clearable_snippet_field() const;
    // 編集 1 つの後の場所のずれ（replace の 1 か所から）。
    // 今の場所の外の編集なら終わる。補完の追加の編集つきの確定
    // （apply_completion_pieces が snippet_follows_pieces_ を立てる間）だけは
    // 編集 1 つずつ後ろから写し、どの場所にも掛からない編集は場所を
    // ずらすだけで終わらない（#2266 のレビュー m1）。ほかの整形の道
    // （行コメント・整形・ドラッグ・rename）は終わる（再レビュー m1）。
    void follow_snippet(const core::Edit &edit, const EditLines &lines);
    [[nodiscard]] static std::optional<std::vector<core::SnippetField>>
    snippet_fields_after_pieces(const SnippetSession &session,
                                std::span<const core::VimBlockEdit> pieces);
    // 意図の出口: 文書・モードが変わったか、キャレットが全部の場所の外なら終わる。
    void settle_snippet();
    // 意図の出口の補完の面（settle_completion）と穴埋め（settle_snippet）と説明の落ち着きの待ち
    // （settle_note_wait・#2347）の 3 つ（apply の長さの上限のため 1 行にまとめた）。
    void settle_completion_and_snippet();
    // Vim の engine の補完の確定（index は engine の語の位置）の前に、確定で入る候補と語の頭を引く
    // （スニペットか追加の編集を持つ候補か、追加の編集を resolve で引く候補だけ・#2270）。
    [[nodiscard]] std::optional<std::pair<core::Offset, core::CompletionEntry>>
    vim_snippet_choice(std::optional<std::size_t> index) const;
    // engine の確定の後に、その候補の追加の編集を当て（#2266・resolve で引く候補は
    // 確定を確かめた後に頼む・#2270）、スニペットなら穴埋めを始める。
    void
    begin_vim_snippet(const std::optional<std::pair<core::Offset, core::CompletionEntry>> &choice);
    // 印つきの本文を読んだ結果 read を range に入れて穴埋めを始める（insert_snippet
    // と自分で登録する スニペットの 1 本・スイッチ snippets がオフなら場所なしの平文）。
    void insert_read_snippet(const core::OffsetRange &range, const core::LspSnippet &read);

    // ------------------------------------ 自分で登録するスニペット（ADR
    // 0205・EditorControllerUserSnippet） F1 の 2 つの操作（決定
    // 2・5）。読み直しは今の読みの後にもう 1 回頼み、読んだ数を知らせる。
    void accept(const OpenSnippetFolder &);
    void accept(const ReloadSnippets &);
    // まだ頼んでいなければフォルダの読みを 1 回頼む（補完の面を開く入口・決定 5）。
    void request_user_snippets();
    // 意図の出口の 1 か所（起動画面の読みを頼む settle_start_screen の終わり・#2273）。最初の frame
    // の 合図の後で、まだ頼んでいなくて snippettab か snippettabvim がオンなら 1 回頼む。起動では
    // 最初の frame の合図の意図、起動の後にスイッチをオンにしたときはスイッチを変えた意図の出口で
    // 頼む。打鍵ではスイッチが変わらないので頼まない。
    void settle_user_snippet_read();
    // 読みを頼む 1 か所。読みが届く前なら、届いた後にもう 1
    // 回頼む印だけを立てる（読みを重ねない）。
    void read_user_snippets();
    // 合図の道: 頼んだ読みとフォルダを開く頼みの結果を採る（頼んでいなければ口を呼ばない）。
    void collect_user_snippets();
    // 読んだ結果の知らせ（最初の 1 つと残りの数・決定 5）。reloaded は操作で読み直した後。
    void notice_user_snippets(const core::UserSnippetBook &book, bool reloaded);
    // 今の文書の言語（core::lsp_language_id の名前）。
    [[nodiscard]] std::string_view snippet_language() const;
    // 手で開いた面に並べるスニペットの候補を session に置く（決定 7）。
    void offer_user_snippets(CompletionSession &session) const;
    // 面の row 番目の候補が自分で登録するスニペットなら、変数の値つきで入れて真（決定 6・7）。
    [[nodiscard]] bool chose_user_snippet(const CompletionSession &session, std::size_t row,
                                          const core::OffsetRange &range);
    // スニペット snippet を range に変数の値つきで入れる（決定 6）。
    void insert_user_snippet(const core::OffsetRange &range, const core::UserSnippet &snippet);
    // 変数の値（決定 6）。位置 at はスニペットを入れる所。
    [[nodiscard]] std::vector<core::SnippetVariable> snippet_variables(core::Offset at) const;
    // prefix ＋ Tab（決定 8）。Tab の順は 面 → 穴埋め → これ → 字下げ。読んだスニペットが無ければ
    // 入口の 1 分岐で偽。通常モードは accept(ShiftIndent)、Vim の INSERT は打った鍵の入口が読む。
    [[nodiscard]] bool snippet_prefix_took();
    [[nodiscard]] bool vim_snippet_prefix_took(const core::VimKey &key);
    // キャレットの直前の語とぴったり同じ prefix
    // のスニペットを展開する（両方のモードの共通の後半）。
    [[nodiscard]] bool expanded_prefix();

    // -------------------------------------------
    // 補完の確定の追加の編集（#2266・EditorControllerAdditionalEdits）。スイッチ autoimport が
    // オンか。
    [[nodiscard]] bool auto_import_on() const noexcept;
    // 候補の確定が本文を変えるか（#2266 のレビュー m2・#2264 の
    // 2 回目のレビュー m1）。入れる字が今の本文と違う（same_spelling が偽）か、
    // 自分のスニペットの候補（面の字は 1 行目の下見で、確定は本文の全部を入れる）か、
    // 追加の編集が実際に当たる（landing_edit_plan に値がある・再レビュー m2）。
    // main は確定の本体の編集。completion_commits・spelled_out・
    // engine_confirm_took の 3 か所がこの 1 本だけを読む。
    [[nodiscard]] bool commit_changes_text(const core::CompletionEntry &entry,
                                           const core::VimBlockEdit &main,
                                           bool same_spelling) const;
    // 確定で追加の編集が実際に当たる計画（スイッチ・矩形の INSERT・
    // 範囲・重なり・上限・後ろの外し）。当てる 2 か所と commit_changes_text が読む。
    [[nodiscard]] std::optional<core::CompletionEditPlan>
    landing_edit_plan(const core::VimBlockEdit &main, const core::CompletionEntry &entry) const;
    // 追加の編集つきの確定を apply_edits_per_piece で当てる（穴埋めの場所は編集 1 つずつ写す）。
    void apply_completion_pieces(const core::CompletionEditPlan &plan, core::Offset caret,
                                 core::EditBoundary boundary);
    // 答えの候補の列（completion_entries_of の順）。スイッチがオフなら追加の編集を持つ候補を外す。
    [[nodiscard]] std::vector<core::CompletionEntry>
    server_entries(const core::LspCompletionList &list) const;
    // 本体 main と候補の追加の編集を 1 つの列に組む（core::completion_edit_plan の 1 本）。追加の
    // 編集が無い・スイッチがオフ・検査に外れたら値なし（本体だけを当てる）。
    [[nodiscard]] std::optional<core::CompletionEditPlan>
    additional_edit_plan(const core::VimBlockEdit &main, const core::CompletionEntry &entry,
                         std::optional<core::Offset> fresh_from) const;
    // 通常モードの確定の編集（range を text で置き換える・スニペットなら穴埋め・追加の編集が
    // あれば 1 つの undo の単位で一緒に）。
    void commit_completion_entry(const core::OffsetRange &range, const std::string &text,
                                 const core::CompletionEntry &entry);
    // 補完の確定の前の `completionItem/resolve`（#2270・EditorControllerCompletionResolve）。
    // 通常モードの確定（accept(ChooseCompletion)）と Vim の vim_resolved_entry が呼ぶ。
    // 頼める候補なら答えを短く待ち、届いた追加の編集を持たせた候補を返す
    // （頼めない・届かなければ entry のまま）。
    [[nodiscard]] core::CompletionEntry resolved_entry(core::CompletionEntry entry);
    // 席 slot に時間切れの後の resolve が答えを待つ列に残っている（その間は頼まない）。
    [[nodiscard]] bool resolve_overdue(LanguageServerSlot slot) const;
    // 確定で待つ resolve の id（飛んでいる同じ項目の説明の resolve
    // か、新しく送ったもの・#2347）と、 待ちの時間切れの後始末。
    [[nodiscard]] std::optional<std::int64_t>
    commit_resolve_id(LanguageServerSlot slot, const std::shared_ptr<const core::JsonValue> &item);
    void resolve_timed_out(LanguageServerSlot slot, std::int64_t id);
    // Vim の INSERT の確定の resolve（#2270・段 R2）。再生の中・矩形の INSERT では頼まず、録画中に
    // 届いた字を消す編集は外す（本体だけ）。chosen_vim_row（語の前）と begin_vim_snippet（確定の
    // 確かめの後）が呼ぶ。
    [[nodiscard]] core::CompletionEntry vim_resolved_entry(core::CompletionEntry entry);
    // Vim の INSERT の確定の後の追加の編集（INSERT の単位に畳む）。本体の新しい頭を返す。
    [[nodiscard]] core::Offset apply_vim_additional_edits(core::Offset origin,
                                                          const core::CompletionEntry &entry);

    // ------------------------------------------------- Vim のモードの鍵の問い（ADR 0210・#2476）
    // EditorControllerVimKeys.cpp の群だけが vim_keys_question_ を読み書きする。
    void accept(const AnswerVimKeys &intent);
    void accept(const FocusVimKeysAnswer &intent);
    void accept(const ScrollVimKeys &intent);
    void accept(const CloseVimKeys &);
    void ask_vim_keys();
    void open_vim_keys_list();
    void close_vim_keys_before(const EditorIntent &intent);
    // 開いたままの IME の字を捨てるときの 1 行の知らせ（ADR 0210 の決定 3）。
    [[nodiscard]] bool drops_open_ime() const noexcept;
    [[nodiscard]] bool keeps_ime_notice(const EditorIntent &intent) const noexcept;
    void drop_composition(const core::Composition &composition);
    void drop_commit(std::string_view utf8);
    void tell_ime_dropped();
    // 設定の面か鍵の問いの面が開いているか（ほかの面を出さない読み）。
    [[nodiscard]] bool modal_open() const noexcept;
    // Windows の側に合わせた Vim のモードの実行。受けたら真。
    [[nodiscard]] bool ran_windows_operation(core::EditorOperation operation);
    [[nodiscard]] bool shifted_windows_tab(core::IndentShift shift);

    // ---------------------------------------------------------------- 設定の面（ADR 0170・#1016）
    // EditorControllerSettings.cpp の群だけが settings_ を読み書きする（2026-11-18 の追補 2）。
    void accept(const OpenSettings &);
    void accept(const CloseSettings &);
    void accept(const RevertSettings &);
    void accept(const StepSettings &intent);
    void accept(const ChangeSetting &intent);
    void accept(const ChooseSettingsPreset &intent);
    void accept(const FilterSettings &intent);
    void accept(const JumpSettingsSection &intent);
    void accept(const FocusSettingsRow &intent);
    void accept(const ScrollSettings &intent);
    // ui が配置の変わり目に寄せて描いた送り（#2523）。合図で、使う人の操作ではない（is_signal）。
    void accept(const SettingsScrollSettled &intent);
    // 選ぶ欄の一覧（#1926・同じ群）。
    void accept(const OpenSettingsChoice &);
    void accept(const PointSettingsChoice &intent);
    void accept(const ScrollSettingsChoice &intent);
    void accept(const ChooseSettingsChoice &);
    void accept(const CloseSettingsChoice &);
    void accept(const TypeSettingsChoice &intent);
    void accept(const SettingsChoiceTimeout &);
    // 開いている一覧の選択肢の数（一覧が無ければ 0）と表示値。
    [[nodiscard]] std::size_t settings_choice_count() const noexcept;
    [[nodiscard]] std::optional<SettingsChoiceView> settings_choice_view() const;
    // 入口の 1
    // か所（apply）。面が開いていて、意図が面の意図でも使う人の操作でない意図でもなければ、
    // 写す前に閉じて保存する。
    void close_settings_before(const EditorIntent &intent);
    // 写す前の片付けの 3 つ（設定の面・待ちの鍵・`:s///c` の問い）を順に呼ぶ。
    void settle_before(const EditorIntent &intent);
    void settle_after();
    // 閉じて、開いたときの写しと違えば 1 回だけ書く（失敗は状態と 1 行の知らせと覚え）。
    void close_settings();
    // 先に効かせた設定を 1 回だけ書く（閉じるときと、鍵の問いの答え）。
    void save_previewed_settings();
    // 窓を閉じるとき（EndSession）に、面で変えて書けなかった設定をもう 1 回だけ書く。
    void retry_unsaved_settings();
    // 設定をその場で効かせる（保存しない・設定の面と `.nibrc` の 1 本）。
    void preview_settings(core::EditorSettings settings);
    // 設定の希望値から表示言語を解決し直す（`:set language=`・設定の面・`.nibrc` の 1 本）。
    void resolve_display_language();
    // 見えている行の鍵（settings_rows の添字の後ろに「言語サーバー」の節の行と畳みの 1
    // 行・#1945）。
    [[nodiscard]] std::vector<std::size_t> visible_settings_rows() const;
    [[nodiscard]] std::optional<std::size_t> focused_settings_row() const;
    // 鍵 key の行の節。
    [[nodiscard]] core::SettingsSection settings_section_of(std::size_t key) const noexcept;

    // ------------------------------------- 設定の「言語サーバー」の節（LSP 段 S4・#1945）
    // EditorControllerLanguageServerRows.cpp の群だけが探しの結果を読み書きする。
    // 表の順の全部の行（表に無い言語の命令の行はその後ろ）。
    [[nodiscard]] std::vector<LanguageServerRowView> language_server_rows() const;
    [[nodiscard]] LanguageServerRowView known_server_row(std::size_t index) const;
    // 見えている行（rows の添字・畳んでいれば畳んでも出す行だけ）。
    [[nodiscard]] std::vector<std::size_t>
    shown_language_server_rows(const std::vector<LanguageServerRowView> &rows) const;
    [[nodiscard]] LanguageServerRowState
    configured_state(std::span<const core::Language> languages) const;
    void describe_configured(LanguageServerRowView &view, const std::string &command) const;
    // 面を開いたときに探しを頼み、合図の道で結果を採る（走っていなければ port を呼ばない）。
    void request_language_server_search();
    void collect_language_server_search();
    // 行 index の「使う」「外す」（rows の数なら「ほかの N 言語を見る」）。
    void act_on_language_server_row(std::size_t index);
    [[nodiscard]] bool used_commands(std::vector<std::pair<std::string, std::string>> &commands,
                                     std::size_t index) const;
    void restart_language_servers_of(std::string_view command);
    void unfold_language_server_rows(const std::vector<LanguageServerRowView> &rows);
    // 命令の行が変わった言語の席を止め、失敗の控えを消し、起こすかを決め直す。
    void
    follow_language_server_commands(const std::vector<std::pair<std::string, std::string>> &before,
                                    const std::vector<std::pair<std::string, std::string>> &after);
    // 配達に載せる IME の構え（面が開いている間は閉じ直さない・#1836）。
    [[nodiscard]] ImeStance shown_ime_stance() const;

    // ---------------------------------------------------------------- `.nibrc`（ADR 0206）
    // EditorControllerNibrc.cpp の群だけが読み書きする。起動で 1 回読んで重ねる（決定 3・#2373）。
    void accept(const ReadNibrc &);
    [[nodiscard]] core::DisplayText nibrc_failure_notice(NibrcFailure failure) const;
    void note_nibrc(core::DisplayText notice);
    void adopt_nibrc(const core::NibrcOverlay &overlay);
    // 段 3a（#2443）: 「カスタマイズを開く」と、`.nibrc`
    // のタブの診断。診断を作り直すかは意図の出口の settle_nibrc_diagnostics の 1
    // か所が決め、作るのは check_nibrc の 1 本（core の検査 1 本と nibrc_diagnostics の写し）。
    void accept(const OpenCustomization &);
    void accept(const OpenNibrcLine &intent);
    // 設定の面を開いたときに 1 回だけ読む、札の行の番号（`.nibrc` が効いていない窓では読まない）。
    void read_settings_nibrc_lines();
    [[nodiscard]] std::optional<std::size_t>
    nibrc_line_in_tab(const core::SettingsSubject &subject) const;
    [[nodiscard]] SettingsRowView settings_row_view(std::size_t index) const;
    void accept(const NibrcCheckTick &);
    [[nodiscard]] bool nibrc_document() const noexcept;
    // 段 3b（#2472）: 保存の検査と断り・保存で効かせる。断るかは nibrc_refusal の 1 本が決め、
    // 値があれば断る（知らせの 1 行と、最初の誤りの本文の位置）。
    using NibrcRefusal = std::pair<core::DisplayText, core::Offset>;
    [[nodiscard]] std::optional<std::size_t> nibrc_place(const core::FilePath &path) const noexcept;
    [[nodiscard]] bool nibrc_in_effect_at(const core::FilePath &path);
    [[nodiscard]] core::NibrcOverlay overlay_nibrc(std::string_view bytes) const;
    [[nodiscard]] std::optional<NibrcRefusal> nibrc_refusal(const core::TextBuffer &text,
                                                            const Document &document,
                                                            const SaveDocument &intent);
    [[nodiscard]] bool refused_nibrc_save(const SaveDocument &intent);
    void adopt_saved_nibrc(const core::FilePath &path);
    void settle_nibrc_diagnostics();
    void check_nibrc();
    // 段 4（#2200）: 変えた値を `.nibrc` の行にも書く。呼ぶのは write_settings と、窓を閉じるときの
    // もう 1 回（retry_unsaved_settings）だけ。知らせと、開いている `.nibrc` のタブの確かめ直しは
    // 意図の出口の settle_nibrc_rewrite が 1 回だけ行う。
    void rewrite_nibrc(const core::EditorSettings &settings);
    void settle_nibrc(const std::string &bytes);
    [[nodiscard]] bool placed_nibrc_rewrite(const core::NibrcChange &change, bool last);
    void tell_nibrc_rewrite(std::size_t kept, bool readable);
    void miss_nibrc_rewrite(const core::NibrcRewrite &rewrite, bool readable);
    [[nodiscard]] core::DisplayText nibrc_kept_notice(std::size_t line) const;
    void settle_nibrc_rewrite();
    [[nodiscard]] bool nibrc_tab_open() const;
    [[nodiscard]] bool refused_nibrc_unmap(const core::ExMapRequest &request);

    // ---------------------------------------------------------------- 起動画面（ADR 0172）
    // EditorControllerStartScreen.cpp の群だけが読み書きする。
    // 最初の frame の合図（決定 3）。以後は起動画面の鍵を受け、出口が起動画面を数え始める。
    void accept(const FirstFramePresented &);
    // 行のクリック（決定 4）。選びの有無に依らず押した行を実行する。
    void accept(const ChooseStartEntry &intent);
    // 起動画面が出る条件（決定 1・追補 2026-11-11）。状態は持たず、毎回アクティブな文書と入力の
    // 状態から決める。
    [[nodiscard]] bool start_screen_shown() const noexcept;
    // 起動画面の選べる行の列（読んだ履歴とブックマーク・「はじめる」の 3 行）。
    [[nodiscard]] std::vector<core::StartEntry> start_screen_entries() const;
    [[nodiscard]] std::optional<StartScreenView> start_screen_view() const;
    // 起動画面の鍵の振り分け（決定 4・追補の 5）。受けた意図は写さない。
    [[nodiscard]] bool route_start_screen(const EditorIntent &intent);
    // 行 1 つの実行（open_listed の 1 本か、操作の頼み）。
    void run_start_entry(const core::StartEntry &entry);
    // 合図の道で届いた読みを採る（決定 3・追補 25）。読みが走っていなければ port を呼ばない。
    void collect_start_lists();
    // 履歴かブックマークを書いた印（追補 25）。次に起動画面が出たときに読み直す。
    void mark_start_lists_stale() noexcept;
    // 履歴から外した path を起動画面の読んだ列から外す（追補 11）。読みが走っていれば覚えて、届いた
    // 列からも外す（読み直しの間に外した行が戻らない・#1495）。
    void drop_start_entry(const core::FilePath &path);
    // 意図の後に、条件が偽なら選びを消し、出ていない → 出ているに変われば読みを頼む（追補の 5・
    // 25）。
    void settle_start_screen();

    // VimEffect の写し先。選択肢が増えたら std::visit がここで足りずコンパイルが落ちる
    // （CPP-002 / ADR 0012 の決定 3）。どれも既存の 1 本の経路を呼ぶだけ（ARC-001）。
    void perform(const core::VimNoEffect &);
    void perform(const core::VimOpenCommandLine &);
    void perform(const core::VimOpenSearch &effect);
    void perform(const core::VimMoveTo &effect);
    void perform(const core::VimNavigate &effect);
    void perform(const core::VimSelect &effect);
    void perform(const core::VimRemoveRange &effect);
    void perform(const core::VimRemoveLines &effect);
    void perform(const core::VimInsertString &effect);
    void perform(const core::VimNewLine &);
    void perform(const core::VimInsertAt &effect);
    void perform(const core::VimReplaceRange &effect);
    // 矩形の 3 つ（ADR 0035 の決定 3）。行ごとの置き換えを 1 つの Edit に畳んで写すので、
    // undo は矩形 1 つで 1 単位になる。
    void perform(const core::VimRemoveBlock &effect);
    void perform(const core::VimReplaceBlock &effect);
    void perform(const core::VimInsertBlock &effect);
    // engine が添えた `'.` を置き直す（VimReplaceBlock と `:sort` の VimReplaceRange・#2435）。
    void record_last_change(const core::VimMarkPosition &at);
    // Vim の矩形と Ex の行の命令の行ごとの列（改行は LF 換算）を文書の改行へ直し、apply_pieces へ
    // 窓の先頭を動かさない形（PiecesTop::unmoved）で渡す（#2243）。
    void apply_block(const std::vector<core::VimBlockEdit> &edits, core::Offset caret,
                     core::EditBoundary boundary);
    // 通常モードの列の編集（行コメント #2150・字下げの作り直し #2231・選んだ文字のドラッグ #2186・
    // 補完の追加の編集・F1 の字下げ）。apply_pieces へ窓の先頭を送る形（PiecesTop::kept）で渡す。
    void apply_edits_per_piece(std::vector<core::VimBlockEdit> edits, core::Offset caret,
                               core::EditBoundary boundary);
    // 編集の列を 1 回の置き換え（undo 1 単位）に畳み、マークともう 1 つの枠は整形の道
    // （FormattingPieces と、積んだ単位の列の形）で編集ごとに写す 1 本。`u` `Ctrl-r` と Ctrl+Z /
    // Ctrl+Y も同じ列で写す（#2243・#2384）。列は文書の改行の形。
    void apply_pieces(std::vector<core::VimBlockEdit> edits, core::Offset caret,
                      core::EditBoundary boundary, core::PiecesTop top);
    // 列（空でない）を覆う 1 つの置き換えの区間と本文、と、それを当てる 1 本（単位は残さない）。
    [[nodiscard]] core::FormattedSpan spanned_pieces(std::vector<core::VimBlockEdit> edits,
                                                     core::Offset caret) const;
    void replace_pieces(const core::FormattedSpan &formatted, core::EditBoundary boundary,
                        core::PiecesTop top);
    // Vim の矩形と Ex の行の命令の行ごとの列（LF 換算）を文書の改行へ直した列。
    [[nodiscard]] std::vector<core::VimBlockEdit>
    document_pieces(const std::vector<core::VimBlockEdit> &edits) const;
    // 矩形の INSERT の Esc（ADR 0035 の追補 #1042）。写した編集を 1 行目の INSERT の単位に畳む。
    void fold_block_into_insert(const std::vector<core::VimBlockEdit> &edits, core::Offset caret);
    // `.` の再生（ADR 0030 の決定 7）。鍵を同じ accept の経路へ流すだけで、`.` は記録されない
    // ので再帰は深さ 1 で止まる。UI・IME・描画は通らない。
    void perform(const core::VimReplay &effect);
    void interrupt_vim_insert();
    // INSERT の `Ctrl-o` の命令を待つ間の割り込み（Ctrl+Z・全選択など・ADR 0182 の決定 8）。
    void interrupt_vim_pause();
    // 使う人が頼んだ開く（open_document の入口）の前に、INSERT の `Ctrl-o` の待ちとイージー
    // モーションの印を捨てる（ADR 0182 の決定 8 の割り込みと同じ vim_interrupted と
    // dropped_easymotion の道・#2241）。回数・オペレータ・レジスタの待ちは捨てない（ADR 0159 の追補
    // 5）。
    void interrupt_vim_wait_for_open();
    void perform(const core::VimUndo &);
    void perform(const core::VimRedo &);
    // `gt` `gT`（ADR 0057 の決定 3）。窓の SwitchTab と同じ accept の 1 本へ写す。
    void perform(const core::VimSwitchTab &effect);
    // `Ctrl-w` の窓の命令（ADR 0148 の決定 7）。2 枠の意図が入るまで何もしない。
    void perform(const core::VimWindowCommand &command);
    void perform(const core::PaneSizing &sizing);
    // 鍵で枠の大きさを変える 1 本（ResizePane・Vim の Ctrl-w・Ex の :resize・ADR 0148 の
    // 2026-11-22 の追補の決定 4）。窓から届いた境界の寸法と今の比から sized_share を呼ぶ。
    void resize_pane(core::PaneSizing sizing);
    // もう 1 つの枠の寸法（追補の決定 5・届く前は操作中の枠の値）。
    [[nodiscard]] const core::TextViewGeometry &other_geometry() const noexcept;
    // もう 1 つの枠を、操作中の枠の形で読む写しにその枠の行数を置いた状態。
    [[nodiscard]] std::optional<EditorState> other_pane_viewed() const;
    // `:s///c` の 1 歩（ADR 0168 の決定 6）。置く当たりを写し、問いを開くか続けるか終える。
    void perform(const core::VimConfirmSubstitute &effect);
    // `:s///c` の問いが 1 単位だけ置き、畳んだ Edit
    // がその単位と同じなら、その単位の列の形（#2384）。
    [[nodiscard]] std::shared_ptr<const core::EditTrace>
    kept_question_trace(const SubstituteQuestion &question, const core::Edit &covering) const;
    // INSERT にいるあいだの編集は 1 つの undo 単位に吸収する（ADR 0015 の決定 5）。
    [[nodiscard]] core::EditBoundary vim_boundary() const noexcept;

    // lines はマークの行の直し方。編集の列（FormattingPieces・矩形も apply_pieces から）なら
    // マークは行ごとに直し（marks_block_adjusted・#1361）、VimLineMarks::kept（VimReplaceRange
    // が渡す）なら行をその場で書き換えた置き換えでマークの行を動かさない（#1360）。
    void replace(const core::OffsetRange &range, std::string_view text, core::EditBoundary boundary,
                 EditLines lines = core::VimLineMarks::shifted);
    // 列の単位（FormattingPieces）の置き換え。replace に窓の先頭を送る読みを足す（#2269・#2274）。
    void replace_by_pieces(const core::OffsetRange &range, std::string_view text,
                           core::EditBoundary boundary, std::span<const core::VimBlockEdit> pieces);
    // Vim のモードで eol の旗が立つ文書の置き換えの範囲と本文（ADR 0188 の決定 3 (a)）。空の本文に
    // 本文を足すなら最後の改行も足し、engine を通らない編集が除いた本文を全部消すなら最後の改行も
    // 消す（空で旗が立つ本文にする）。ほかは頼まれたまま。
    [[nodiscard]] std::pair<core::OffsetRange, std::string>
    vim_end_of_line_kept(const core::OffsetRange &range, std::string_view text) const;
    // engine の印が残っていれば（効果が本文を置き換えなかった鍵）、空の単位を積む
    // （ADR 0181 の決定 3）。積む口はこの 1 か所。印は鍵ごとに perform_vim_effect が
    // 置き、replace が編集を積めば消す。restore は効果を写す前のキャレット。
    // changed は engine の印の位置（VimStep.change.at）で、`'.` と変更の列はそこに置く（Vim が
    // changed_* に渡した位置・#2231 のレビュー m3）。無ければキャレット。
    void push_empty_unit(core::Offset restore, std::optional<core::TextPosition> changed);
    // u / Ctrl-r が戻した行の行頭を changed_* の位置に足す（#1374）。
    void note_vim_undone(const core::Edit &edit);
    // 鍵の効果を写す 1 か所（stepped_vim から）。鍵の印を置いてから写し、残った印を空の単位にする。
    void perform_vim_effect(const core::VimStep &step);
    // 全部の行を消した鍵（ADR 0188 の決定 3 (a)）。eol の文書なら最後の改行も消して空の本文にする。
    void remove_every_line(const core::VimStep &step);
    void move_caret_to(core::Offset caret, core::SelectionAnchoring anchoring,
                       core::CaretAffinity affinity = core::CaretAffinity::leading);
    void accept(const PointText &intent);
    // 続けて押した 2 回目と 3 回目（#1250）。pointed_character は押した点の下の文字の先頭
    // （キャレットの境目でなく、点が右半分にあっても指した文字）。select_clicked は通常モードなら語
    // （Vim の `iw` と同じ範囲）か行（改行まで）を選び、Vim は engine の押しの入口
    // （vim_pointer_selected・鍵ではない）で VISUAL を直に置く。
    [[nodiscard]] std::expected<core::Offset, TextLayoutFailure>
    pointed_character(VisualTextView &view, core::TextCaret caret, float x);
    void select_clicked(core::Offset pointed, PointerClicks clicks);
    void select_clicked_in_vim(core::Offset pointed, PointerClicks clicks);
    // Vim のモードのドラッグと Shift+クリックが VISUAL を始めるか伸ばす（#2188）。
    void extend_pointed_visual(core::Offset pointed, const PointText &intent);
    void pointed_in_vim(const PointText &intent, core::Offset pointed, core::TextCaret caret,
                        bool extends_visual);
    void leave_vim_visual_for_click();
    // VISUAL の間のふつうのクリック（#2501）。キャレットをこの後に置くなら真、VISUAL に残るなら偽。
    [[nodiscard]] bool click_leaves_visual(core::Offset pointed, const PointText &intent);
    [[nodiscard]] std::optional<VimPointerPress> held_vim_press() const;
    // origin は移動の起点（キャレットか、通常モードで選択があるときの選択の端・#1393）。
    [[nodiscard]] bool move_visual(const MoveCaret &intent, core::Offset origin);
    [[nodiscard]] std::expected<core::TextLocation, TextLayoutFailure>
    origin_location(VisualTextView &view, const core::TextLocation &at_caret,
                    core::Offset origin) const;
    // 起点の画面行の側（選択を描いていた側・#1393）。← → の畳みと上下の起点が共用する。
    [[nodiscard]] core::CaretAffinity origin_affinity(core::Offset origin) const noexcept;
    // 上下の移動が本文の最初か最後の画面行で止まったときの着地（本文の先頭か末尾・#1386）。
    void move_to_text_edge(VisualTextView &view, const MoveCaret &intent, std::int64_t rows);
    // PgDn / PgUp の画面の先頭の送り。文字組みに失敗したら false。
    [[nodiscard]] bool page_top_shifted(VisualTextView &view, std::int64_t rows);
    // 画面を動かさずにキャレットを見えている範囲へ入れた位置（#785）。
    [[nodiscard]] std::expected<core::TextCaret, TextLayoutFailure> caret_in_view();
    [[nodiscard]] VisualTextView visual_view();
    void clamp_scroll();
    // もう 1 つの枠の先頭の行を、その枠の寸法で clamp_scroll と同じ規則で収める（境界が動いたとき・
    // ADR 0148 の 2026-11-22 の追補の決定 5）。
    void clamp_other_scroll();
    // NORMAL のキャレットは文字の上に置く。Vim の鍵のあとも、クリックと Ctrl+矢印のあとも、
    // 寄せ方はこの 1 本（決定 5）。通常モードと INSERT では何もしない。
    void settle_vim_caret();
    // 鍵の前のキャレットの行と窓（Vim の先頭を前の鍵から引き継ぐかの入力・#1374）。
    using HeldVimWindow = std::pair<core::LineNumber, ScrollState>;
    core::Offset settle_vim_step(const core::VimStep &step, core::VimMode before,
                                 core::VimMode after, const std::optional<HeldVimWindow> &held);
    [[nodiscard]] bool still_valid_vim_top(const HeldVimWindow &held) const;
    // 鍵の前の窓を保てたら true（キャレットが見えたまま・横は追う・#1374）。
    [[nodiscard]] bool keep_vim_window(const ScrollState &held);
    // engine に文字組みの値を渡す窓か（wrap か格子で幅がある・VimLayoutView と共用）。
    [[nodiscard]] bool vim_rows_layout() const noexcept;
    // INSERT で打った本文の追従（ScrollFollow::vim_typed・#1363）。鍵の前の保留を覚え、鍵の後に
    // 打った本文（と動かない鍵・INSERT へ入る近い鍵）の追従の印を立てる。
    void note_follow_before_key();
    void mark_typed_follow(core::VimMode before, core::VimMode after, const core::VimStep &step);
    [[nodiscard]] bool stepped_near(core::VimMode before, core::VimMode after) const;
    // engine を通らない意図の後に、Vim の NORMAL と VISUAL のキャレットが 1 文字の境（NORMAL は行の
    // 最後の文字の上）から外れていたときだけ寄せる。INSERT は寄せない。入口 apply の終わりの 1 か所
    // から呼ぶ（ADR 0053 の追補 #1309）。
    void keep_vim_character(const EditorIntent &intent);
    // 追従は頼むだけで、スクロールを読む直前に 1 回だけ解決する（ADR 0128 の決定 1・2）。
    void follow_caret();
    void follow_position(core::TextPosition position);
    void settle_follow();
    // 保留の追従の 1 段を解決する（typed は打った本文の歩き・#1363）。文字組みの失敗なら偽。
    [[nodiscard]] bool settled_follow_to(core::TextPosition position, bool typed);
    // 問いの間に文書を離れるときは保留を捨てる（ADR 0128 の決定 7）。
    void drop_pending_follow();
    // controller がスクロールを読む道はこの 1 本（ADR 0128 の決定 2）。
    [[nodiscard]] const ScrollState &settled_scroll();
    // incsearch の preview（ADR 0041 の決定 3・5）。
    void update_search_preview();
    void restore_search_origin(const ScrollState &origin);
    void undone_marks(const core::Edit &edit, const EditLines &lines = core::VimLineMarks::shifted);
    void check_vim_marks();
    void adopt_vim_marks(const std::optional<core::VimMarks> &marks);
    void undo_edit();
    void redo_edit();
    // クリップボードへ書く唯一の口。書けなければ 1 行で知らせて false（ADR 0134 の決定 3）。
    [[nodiscard]] bool clipboard_written(std::string_view text);
    void copy_selection();
    void cut_selection();
    // 貼り付け（ADR 0157）。Ctrl+V は文書の言語で貼り方が決まり（paste_kind_of）、
    // Ctrl+Shift+V は文字だけ、「HTML のまま貼り付け」は fragment のまま。
    // どれも insert_pasted の 1 本で本文に入る。
    void paste_clipboard();
    void paste_html_fragment();
    void paste_markdown(std::string_view fragment);
    void paste_fragment(std::string_view fragment);
    void paste_text();
    void insert_pasted(std::string_view pasted);
    [[nodiscard]] std::optional<std::string> clipboard_html();
    [[nodiscard]] bool pastes_from_os() const noexcept;
    // 描く選択と Ctrl+C / Ctrl+X が覆う本文は同じ 1 本（ADR 0018 の決定 5）。
    [[nodiscard]] core::OffsetRange highlighted_range() const;
    // 矩形 VISUAL のあいだだけ値を持つ（ADR 0035 の決定 2・8）。描く選択も Ctrl+C / Ctrl+X も
    // 同じ行ごとの範囲を使う。
    [[nodiscard]] std::optional<core::VimBlockRange> block_selection() const;
    // 操作中の枠の frame の元（#1572）。VISUAL から開いた `:` の入力行の間は前の選択を描く。
    [[nodiscard]] PaneSource framed_source(const core::VimPattern *pattern) const;
    // 検索強調の値（ADR 0037 / 0102）。入力中は解析値を所有し、確定後は保持結果を借用する。
    // 選択した値と借用はvisible_linesの同期呼出し内だけ生存する。
    using SearchPattern =
        std::variant<core::VimPattern, std::reference_wrapper<const core::VimPattern>>;
    [[nodiscard]] std::optional<SearchPattern> search_pattern() const;
    [[nodiscard]] static const core::VimPattern &frame_pattern(const core::VimPattern &pattern);
    [[nodiscard]] static const core::VimPattern &
    frame_pattern(std::reference_wrapper<const core::VimPattern> pattern);
    [[nodiscard]] static const core::VimPattern *
    pattern_of(const std::optional<SearchPattern> &pattern);
    [[nodiscard]] LineView line_view(const PaneSource &source, LineView view,
                                     const core::OffsetRange &range, core::Offset caret) const;
    // 枠の見えている行。字句器を持つ言語なら色の区間も付け、cache をその枠の覚えで置き換え、
    // 字句器へ通した行の数を lexed に足す（ADR 0156 の決定 8・9）。覚えの鍵は source.tab。
    [[nodiscard]] std::expected<std::vector<LineView>, TextLayoutFailure>
    visible_lines(const PaneSource &source, std::optional<SyntaxStateCache> &cache,
                  std::size_t &lexed) const;
    // settings は文字組みの問いに渡す設定（見せている設定か保存した設定・visible_lines が 1 回
    // 導く）。
    [[nodiscard]] std::expected<std::size_t, TextLayoutFailure>
    screen_rows_of(const LineView &shown, const core::TextViewGeometry &geometry,
                   const core::EditorSettings &settings) const;
    // 格子の見えている画面行（ADR 0140 の決定 5）を frame の grid と grid_scanned に書く。
    // 位置解決と同じ GridCells（本文の索引を借りる）を 1 frame に 1 つ作って切り出す。
    // 失敗は升を読めないとき。構文の色は visible_lines と同じ遡りと覚えで付ける（#839）。
    [[nodiscard]] std::optional<TextLayoutFailure>
    grid_visible_rows(const PaneSource &source, std::optional<SyntaxStateCache> &cache,
                      std::vector<GridRowView> &grid, GridTally &tally) const;
    // もう 1 つの枠の表示値を frame に載せる（ADR 0148 の決定 8）。
    void add_other_pane(EditorFrame &result, const core::VimPattern *pattern);
    // add_other_pane が std::visit で選ぶ 1 対（ADR 0155 の決定 11）。
    void add_other_view(EditorFrame &result, const core::VimPattern *pattern, const PaneView &view);
    void add_other_view(EditorFrame &result, const core::VimPattern *pattern,
                        const PreviewView &view) const;
    void finish_frame(EditorFrame &result, const PaneSource &source, bool gridded,
                      std::size_t lexed);
    // 診断の件数とキャレットの上の診断の文を frame に載せる（ADR 0161 の決定 4）。文はほかの
    // 知らせ（command_message）が無いときだけで、文を出す frame は案内を消す（知らせと同じ）。
    void add_diagnostics(EditorFrame &result) const;
    // ステータスバーに出す診断の文（優先の式の 1 か所）。add_diagnostics が読む。
    [[nodiscard]] std::optional<core::DisplayText> shown_diagnostic_message() const;
    // 枠の側の構文の覚え（ADR 0156 の決定 9）。操作中の枠ともう 1 つの枠は別の覚えを持つ。
    [[nodiscard]] std::optional<SyntaxStateCache> &syntax_cache(core::PaneSide side) noexcept;
    // 操作中でない側の覚え。
    [[nodiscard]] std::optional<SyntaxStateCache> &passive_syntax_cache() noexcept;
    // 1 行の塗る範囲。検索の当たりは見えている画面行の本文の範囲 visible に、
    // 一致の長さの上限ぶんの余裕を前後に足した窓だけを読んで照合する（#556）。
    // 今の当たりはキャレット（incsearch の入力中は preview の当たり）を含む当たり。
    [[nodiscard]] GridLineMarks grid_marks(const PaneSource &source, core::LineNumber line,
                                           const core::OffsetRange &visible,
                                           const core::OffsetRange &selection) const;
    // 本文の変換（入力行が開いていれば空）と入力行の変換（入力行が開いているときだけ）。どちらか
    // 一方にだけ載る（ADR 0061 の決定 4・#635 で面から入力行すべてへ）。
    [[nodiscard]] std::optional<CompositionView> composed() const;
    [[nodiscard]] std::optional<CompositionView> command_composed() const;
    // 録画中のマクロの名前。通常モードでは録画が止まっているので出さない（ADR 0046 の決定 8）。
    [[nodiscard]] std::optional<char> recording_name() const;
    // shown は frame の showcmd の字があるか（#2356・字がある間は案内が引っ込む）。
    [[nodiscard]] core::GuideContext guide_context(bool shown) const noexcept;
    // Vim の showcmd の字（#2356）。Vim のモードで設定がオンで入力行が開いていない間だけ。
    // VISUAL の大きさは shown_size_ に覚え、同じ文書・改訂番号・選択・モード・狙う桁の frame では
    // 数え直さない（打ちかけの鍵がある間は数えない）。
    [[nodiscard]] std::string shown_command();
    [[nodiscard]] std::string shown_visual_size();
    // Vim の NORMAL では IME を切ってあるので変換は来ないはずだが、来たら捨てる（決定 4）。
    // 入力行（面・Ex の行・検索の行）が開いていれば受ける（ADR 0061 の決定 3・#635）。
    [[nodiscard]] bool composition_ignored() const noexcept;
    // 入力行を閉じる 1 本。閉じるときに残っている変換は消す（ADR 0061 の決定 3）。
    void close_command_input();
    // 入力行の取消の 1 本（Esc と、文書が替わるとき・空の行の Backspace・F1 の一覧と保存の形の
    // 一覧が開いている行を閉じるとき）。録画に `<Esc>` を積むのは打った Esc の意図
    // accept(CancelCommand) だけ（#1528）。
    void cancel_command_input();
    // 入力行に届いた鍵が打った鍵なら印を立てる（Vim の getcmdline の some_key_typed・#1528 の
    // レビュー M1）。再生（`.`・マクロ）・`map` の右辺・press_vim_keys（:normal!）の鍵は打って
    // いない。印は close_command_input が倒す。
    void note_command_key() noexcept;
    // 今の鍵が打った鍵か（再生・`map` の右辺・:normal! でない・Vim の KeyTyped）。
    [[nodiscard]] bool keys_typed() const noexcept;
    void note_recorded_line();
    // 録画中の `:` の行で打った鍵を録画の書き手 vim_macro_typed へ積む（#1528・ADR 0046 の
    // 追補）。打った鍵（再生でも `map` の右辺でもない）で、開いている入力行が Ex の行のときだけ。
    void record_command_keys(std::span<const core::VimKey> keys);
    [[nodiscard]] bool records_command_line() const noexcept;
    [[nodiscard]] core::FontFamilies given_fonts() const;
    void reach_font_families();
    // 確定した文字列を Vim の打鍵として流す。`.` の再生とマクロが後で自然に載る（決定 4）。
    void type_as_vim_keys(std::string_view utf8);
    void fail(FileFailure failure);
    // 判定済みの列を本文へ渡す。CP932 の変換だけはポートの向こう（ADR 0080）。
    [[nodiscard]] std::expected<core::TextBuffer, FileFailure> decoded(core::DetectedText text);
    // 成功の値は書いた後の印（ADR 0202 の決定 1）。
    [[nodiscard]] std::expected<WrittenFile, FileFailure>
    write_document(const SaveDocument &intent);
    // 本文 text と文書 document を intent のとおりに書く 1 本（アクティブの write_document と脇の
    // タブの保存・#2202 が共用する）。
    [[nodiscard]] std::expected<WrittenFile, FileFailure>
    write_text(const core::TextBuffer &text, const Document &document, const SaveDocument &intent);
    // 書き方。まだ 1 度も書いていない文書の最初の保存は、確かめと書きの間に出来たファイルも置き
    // 換えない create_new（#2251）。問いの答えの上書きと `:w!`・ほかの名前へは intent のまま。
    [[nodiscard]] FileWriteMode write_mode_of(const Document &document,
                                              const SaveDocument &intent) const;
    // 本文を保存の符号化の断片にする 1 本（ADR 0010・ADR 0137 の決定 4・ADR 0149）。保存と
    // 自動退避が共用する。Shift_JIS と UTF-16 は変換した本文を held に持ち、断片はそれを指す。
    // ending は保存の改行の形で、本文の形と違うときだけ写す（ADR 0010 の追補 #1049 の決定 3）。
    [[nodiscard]] std::expected<std::vector<std::string_view>, FileFailure>
    encoded_parts(const core::TextBuffer &text, core::TextEncoding encoding,
                  core::LineEnding ending, std::string &held);
    [[nodiscard]] std::expected<std::vector<std::string_view>, FileFailure>
    source_parts(std::string source, core::TextEncoding encoding, std::string &held);

    EditorPorts ports_;
    // 製品の形（ADR 0178 の追補 #1809）。F1 の一覧と登録の 2 つの操作だけが読む。
    core::Distribution distribution_;
    // このビルドに音が入っているか。設定の行・`:set` の候補・知らせと、設定を状態に写した所が読む
    // （打鍵の道では読まない・port には問わない）。
    core::TypingSoundMaterial typing_sound_material_;
    EditorState state_;
    core::TextViewGeometry view_geometry_{};
    // 窓の client の物理画素（ADR 0150 の決定 1）。0 は寸法が届く前。
    std::int32_t window_width_ = 0;
    std::int32_t window_height_ = 0;
    // エクスプローラーの面の高さに入る行数（ルート名の行を含む・#1125）。0 は寸法が届く前。
    std::size_t explorer_lines_ = 0;
    // 2 枠の境界の寸法と、もう 1 つの枠の寸法と行数（VisibleLines が運ぶ・ADR 0148 の 2026-11-22 の
    // 追補の決定 4・5）。other_lines_ が 0 なら操作中の枠の値を使う。
    std::optional<core::SplitExtent> split_extent_;
    core::TextViewGeometry other_geometry_{};
    std::size_t other_lines_ = 0;
    std::optional<TextLayoutFailure> layout_failure_;
    // この意図が `.nibrc` の保存を断った知らせ（配達に 1 回だけ載せる・#2472）。
    std::optional<core::DisplayText> nibrc_refused_;
    // 今の意図が描き直しを要るか（EditorDelivery.repaint）。apply の入口で true に戻し、合図
    // （AutosaveTick / PreviewTick）が何も変えなかったときだけ false にする（#813）。
    bool repaint_ = true;
    // 頼まれてまだ解決していない追従の位置。後の頼みが前の頼みを置き換える（ADR 0128 の決定 1）。
    std::optional<core::TextPosition> pending_follow_;
    // 保留の追従が Vim の INSERT で打った本文だけから来たか（ScrollFollow::vim_typed・#1363）。
    // follow_position が偽に戻し、打った鍵の終わりの stepped_vim だけが真にする。
    bool pending_typed_ = false;
    // 打った本文の追従の最後の位置（#1363）。打った後の別の頼み（Esc と `.` の後の寄せ・再生の
    // 中の NORMAL の移動）が保留を置き換えても残り、解決は先にここまで歩いてから保留を 1 回の
    // 追従で解く（Vim は打つ周ごとに update_topline を終えてから次の鍵を読む）。NORMAL の `r<CR>`
    // の edit() が改行を入れる前に先頭を確かめた位置（VimStep.edit_topline・#1374）もここに置く。
    std::optional<core::TextPosition> walked_follow_;
    // Vim が窓を決め直す option（`scrolloff` `wrap` `relativenumber` `hlsearch`）を置いた時点の
    // キャレット（#1432・#1524・Vim 9.1 の実測）。後の鍵の頼みが保留を置き換えても残り、解決は
    // 先にここで新しい設定の追従を 1 回流してから保留を解く（Vim は次の鍵の前に今のキャレットで
    // update_topline を流す）。
    std::optional<core::TextPosition> setting_follow_;
    // 鍵の前の保留の追従が無いか打った本文の追従だったか（note_follow_before_key が置く）。
    bool follow_walks_ = false;
    // 鍵の前のキャレット（INSERT へ入る鍵が下へ 1 行より遠く動いたかを見る・#1363）。
    core::Offset caret_before_key_{0};
    // 行高を変えた設定が頼んだ clamp。新しい幾何が届いた後のスクロールの読みで、追従より先に
    // 1 回だけ解決する（ADR 0128 の決定 8）。
    bool pending_clamp_ = false;
    std::optional<float> wanted_x_;
    // Vim のモードの本文の押しが覚える物（押した点の下の字・ダブルクリックの字・#2188）。読むのは
    // held_vim_press の 1 本で、本文・タブ・枠が変わっていれば使わない。
    std::optional<VimPointerPress> vim_press_;
    // `.` と `@` の再生で流す鍵の列と、それぞれの鍵の入れ子の深さと種類（ADR 0046 の決定 3・4・
    // #1312）。replay_depth_ はいま流している鍵の深さで、再生の外（打った鍵）では空。どれも
    // perform(VimReplay) と queue_replay と replayed_mapped_queue の群だけが書く。
    std::deque<core::VimKey> replay_queue_;
    std::deque<ReplayLevel> replay_levels_;
    // `[count]@a` のまだ積んでいない周（#1341）。queue_replay が置き、next_replay_round が減らし、
    // dropped_replay が捨てる。
    std::vector<ReplayRounds> replay_rounds_;
    // replay_rounds の数（queued_round だけが足す・`.` の 1 周も数える）。
    std::size_t replay_round_count_ = 0;
    // いちばん外の再生で列から流した歩の数（#1351）。perform(VimReplay) が再生の始めに 0 に戻し、
    // replay_step_allowed だけが足す。
    std::size_t replay_steps_ = 0;
    // 流す歩の上限（既定は core::vim_replay_key_limit・limit_replay_keys だけが置き換える）。
    std::size_t replay_key_limit_ = core::vim_replay_key_limit;
    std::optional<std::size_t> replay_depth_;
    // `@` の再生の中で `map` の左辺の途中まで読んだ鍵（#1312）。再生の中だけで持ち、列が尽きたら
    // 待たずに流す。state_ の待ち（打った鍵の分）へ持ち越さない。
    std::vector<core::VimKey> replay_pending_;
    // 再生の外で engine に流す鍵の出どころ（typed か mapped）。typed_unit が表に当たった単位の
    // 間だけ mapped にする。再生の中は replayed が勝つ（measured_vim_step）。
    core::VimKeySource unit_source_ = core::VimKeySource::typed;
    // 言語サーバーが running か打ったときの粒がオンの窓か閉じタグが働き得る文書（#2429）で打った
    // 鍵を流している間だけ立つ（typed_vim_key_with_language が ScopedValue
    // で置く・#1962）。立っている間だけ deliver_vim_key が watched_vim_key を呼ぶ。
    bool typed_watch_ = false;
    // Vim の INSERT で打った鍵を流している間だけ立つ（typed_vim_key_with_language が ScopedValue で
    // 置く・#2258）。立っている間だけ deliver_vim_key が snippet_field_cleared_before を呼ぶ。
    bool snippet_watch_ = false;
    // 直前に打った鍵が、面の無い Vim の INSERT で engine に届いた Ctrl+Y だった（#2321 の段 2c）。
    // 次に打った鍵の入口で倒し、その鍵が `,` なら展開する。使う人のほかの操作でも倒す
    // （forget_unkept_marks）。
    bool emmet_leader_ = false;
    // 通常モードの IME の確定を本文へ入れている間（accept(CommitText) の 1 か所が置く）。打ち始めの
    // 面（#2257）は IME の確定では開かない。
    bool typed_by_ime_ = false;
    // 最後に engine へ流した鍵が打った文字（出どころ typed・map の右辺でも再生でもない）で、
    // INSERT が 1 鍵の引数を待たずに受けたなら、その文字と流す前のキャレット。ほかの鍵を
    // 流したら空（watched_vim_key だけが書き、typed_vim_character が読んで消す）。
    std::optional<std::pair<core::VimCharacter, core::Offset>> typed_insert_;
    // 開いている入力行に打った鍵が 1 つでも届いたか（Vim の some_key_typed）。Ex の行を履歴に
    // 足すのはこれが立っているときだけ（remember(CommandLine)）。note_command_key だけが立て、
    // close_command_input だけが倒す。
    bool command_line_typed_ = false;
    // 表に当たった単位の打った左辺で、右辺の最初の鍵を流した後に録画へ積むもの（#1312）。
    // typed_unit が録画中にだけ置き（ScopedValue で戻す）、recorded_held_lhs が積んで消す。
    std::optional<std::span<const core::VimKey>> held_lhs_;
    // replay_waits の数（replayed_step の Pending だけが足す）。
    std::size_t replay_waits_ = 0;
    // 再生を打ち切った鍵の失敗（Issue #983）。perform(VimReplay) が置き、`.` や `@` を打った鍵の
    // deliver_vim_key が自分の失敗として返して消す（Vim の :normal! は残りの鍵を捨てる）。
    std::optional<core::VimRepeatFailure> replay_failure_;
    // 最後に流した Vim の鍵が窓の先頭を確かめ済みで終えたか（VimNavigate の topline が kept・Vim の
    // VALID_TOPLINE・ADR 0019 の追補 #1232）。stepped_vim が鍵ごとに置き、再生を返した外側の鍵は
    // 中の最後の鍵の値を引き継いで、鍵の終わりの寄せ（追従）を頼まない。perform(VimReplay) が
    // 再生の始めに消す。
    bool vim_top_kept_ = false;
    // engine が Vim の入力行（`:` `/` `?`）を開いた（settle_vim_line が読む・#1549・#1569）。
    bool vim_line_open_ = false;
    // イージーモーションの 1 文字の入力行を開いた（settle_jump_line が読む・確定の外で閉じられたら
    // engine の待ちを捨てる）。
    bool jump_line_open_ = false;
    // 印を出したときの本文の改訂番号・スクロール・タブ・モード（settle_labels が比べる）。
    using LabelsGround = std::tuple<std::size_t, ScrollState, std::size_t, core::EditMode>;
    std::optional<LabelsGround> labels_ground_;
    // 録画中に打った `:` の行を開く前の録画（note_recorded_line が置き、確定・Esc・空の行の
    // Backspace が消し、settle_vim_line が行の捨てられたときに戻す・#1569 の L1）。
    std::optional<core::VimRecordedKeys> recorded_line_;
    // reject を通った断りの数（ran_ex_result が命令の要求の断りを Vim の did_emsg として読む・
    // #1549・まとめ枝 #1563）。
    std::size_t refusals_ = 0;
    // 再生の編集を畳む起点（ADR 0046 の決定 3）。再生の外では空。perform(VimReplay) が置いて
    // 消し、再生の中で文書が替わったら reopen_replayed_unit が入った文書の値へ置き直す。
    std::optional<core::EditHistory> replay_history_;
    // 畳みの起点から後で undo を流したか・その後に保存したか（#1672・merge_replayed_edits が
    // 保存時点を写す after_units_folded の unsure）。起点を置く所と再生の終わりが倒す。
    bool replay_undone_ = false;
    bool replay_save_unsure_ = false;
    // 名前の変更の入力行を開いた問い（#2004・ADR 0194 の決定 7）。入力行を開くときに置き、Enter で
    // 使って消す（Esc の後に残っても、次に入力行を開くときに置き直す）。
    std::optional<RenameAsked> rename_asked_;
    // 流している鍵の engine の印（ADR 0181）。stepped_vim が効果を写す間だけ置き、replace が
    // 本文を置き換える編集を積めば消す。残れば push_empty_unit が空の単位を積む。
    std::optional<core::VimChange> vim_change_;
    // engine の効果を写している間か（ADR 0182 の決定 8）。replace はこの間の編集を割り込みと
    // 数えず、外の道（通常モードの意図）の編集だけが INSERT の `Ctrl-o` の印を捨てる。
    bool in_vim_effect_ = false;
    // 流している鍵の効果を controller が果たせたか（`]d` `[d` で跳べた・`gl` で札を出せた・#1939 の
    // レビュー R3 の推奨 3）。engine は診断を知らないので歩は失敗のまま返し、stepped_vim がこれで
    // 成功の歩に読み替える（Neovim の `]d` は跳べれば成功・マクロと map の右辺の残りが流れる）。
    bool vim_effect_landed_ = false;
    // 流している鍵で Vim が changed_* に渡した位置（engine の印 VimStep.change の位置・undo / redo
    // は戻した行の行頭）。stepped_vim が鍵の始めに置き、先頭を前の鍵から引き継ぐかの判定
    // （vim_top_still_valid）だけが読む（#1374・ADR 0181 の決定 6 と追補）。
    std::optional<core::TextPosition> vim_changed_from_;
    std::optional<core::TextBuffer> replay_text_;
    // 同じ意図の中で読めなかったタブの数（ADR 0059 の「知らせの文言」）。begin_intent が 0 に戻す。
    std::size_t unreached_tabs_ = 0;
    // 起動の途中（コンストラクタの中）は表示形式の問いを判定しない（ADR 0140 の決定 2）。
    bool starting_ = true;
    // `.nibrc` を読んだか（ADR 0206 の決定 3・#2373）。窓で 1 回だけ読む。
    bool nibrc_read_ = false;
    // `.nibrc`
    // のタブの診断を最後に作った鍵（#2443）。タブの退避番号・本文の改訂番号・表示言語の組で、
    // 同じなら作り直さない。nibrc_check_timer_ はこの意図が頼む落ち着きの待ち（出口の
    // settle_nibrc_diagnostics が毎回決める）。
    using NibrcChecked = std::tuple<AutosaveId, std::size_t, core::DisplayLanguage>;
    std::optional<NibrcChecked> nibrc_checked_;
    bool nibrc_check_timer_ = false;
    // 落ち着きの待ちを最後に頼んだときの本文の改訂番号（検査で消す）。同じ改訂番号のまま流れる意図
    // （本文を変えない合図・操作）では張り直さない（#2443 のレビュー A）。
    std::optional<std::size_t> nibrc_timed_revision_;
    // `.nibrc` の行に当て終えた設定（#2200 の段 4）。書き直しは「これと違う値」と、書けなかった残り
    // nibrc_pending_（鍵 → 書けなかったときに行にあった値）を当てる。値なしは `.nibrc` を使って
    // いない窓で、ファイルに触れない。nibrc_seen_ は最後に読めた中身（読めない間に残りを決める）。
    std::optional<core::EditorSettings> nibrc_settled_;
    std::map<std::string, std::string, std::less<>> nibrc_pending_;
    std::string nibrc_seen_;
    // 読めない（消えた）事を知らせたか。読めたら数え直す。
    bool nibrc_missing_told_ = false;
    // この意図の書き直しの知らせ・書き直したか・失敗したか（出口と次の意図の入口で消す）。
    std::optional<core::DisplayText> nibrc_rewrite_notice_;
    bool nibrc_rewritten_ = false;
    bool nibrc_failed_now_ = false;
    // 面が同じフォルダを頼んだ控え（ADR 0062 の決定 14・15）。券は面を開くたびに進み、ほかは
    // 面を開くときに置き直す。面が閉じている間は読まない。
    PaletteFolder palette_folder_;
    // フォルダの券の通し番号（ADR 0162 の決定 5）。プロセスで 1 つで、Ctrl+P
    // の面とエクスプローラーが 頼むたびに進める。
    std::uint64_t folder_tickets_ = 0;
    // FolderPort に最後に頼んで最後の batch がまだ届いていない券。port は新しい要求で前の要求を
    // やめるので、仕事中の券は 1 つだけ。
    std::optional<std::uint64_t> folder_live_;
    // エクスプローラーが頼んで読み終えていないフォルダ（決定 5）。ルートを替えると捨てる。
    std::optional<ExplorerFolder> explorer_folder_;
    // 読み直しを待っているフォルダの経路（#2226 の段 1）。読み込み済みの印を残したまま、まだ読んで
    // いないフォルダの後に 1 つずつ頼む。同じ経路は 1 つだけ。ルートを替えると捨てる。
    std::vector<core::FilePath> explorer_stale_;
    // 控えのうち使う人が手で頼んだフォルダ（失敗を知らせる）と、最後の読みが失敗したフォルダ
    // （合図と保存では頼まない）。どちらもルートを替えると捨てる（裁定 m1）。
    std::vector<core::FilePath> explorer_asked_;
    std::vector<core::FilePath> explorer_failed_;
    // 面が消えている間に新しいファイルを保存したか。面を出したときに 1 回読み直して消す（裁定
    // m2）。
    bool explorer_stale_on_show_ = false;
    // 面が全文検索を頼んだ控え（ADR 0167 の決定 1・4・5）。面が `!` の出どころの間だけ pattern を
    // 持ち、意図の出口の settle_project_search が検索語の変化と面の閉じを拾う。
    PaletteProjectSearch project_search_;
    // 探して見る面のプレビューの読みの券と保持（ADR 0189 の決定 4・段 P2）。
    FinderPreviews previews_;
    // 全文検索の券の通し番号（プロセスで 1 つ・検索語が変わるたびに進める）。
    std::uint64_t project_tickets_ = 0;
    // 要求の後で ProjectSearchPort にまだ batch が残っているかもしれない間は真（WorkCompleted で
    // collect してたまりを空にする）。collect が空を返し、今の要求が終わっていれば偽に戻す。頼んで
    // いない間は port を呼ばない（verify_quiet_paths）。
    bool project_draining_ = false;
    // 当たりを開いた後にキャレットを置く先（決定 5）。置いた・開けなかったら消す。
    std::optional<ProjectHitLanding> project_landing_;
    // 面を開いたときに控えた診断の候補の指す所（#1939）。候補の command がこの列の位置。
    std::vector<PaletteDiagnostic> palette_diagnostics_;
    // 面を開いたときに控えた今の文書のマークの候補の指す所（#1932）。候補の command
    // がこの列の位置。
    std::vector<PaletteVimMark> palette_vim_marks_;
    // 最後に届いた参照の答え（#1947・次の答えまで `&` の一覧に出す）と、面を開いたときに控えた
    // 参照の候補の指す所（候補の command がこの列の位置）。
    std::optional<LanguageDefinition> held_references_;
    std::vector<PaletteReference> palette_references_;
    // 最後に届いた記号の答えとその文書（#1955・次の答えまで `%` の一覧に出す）と、面を開いたときに
    // 控えた記号の候補の指す所。
    std::optional<std::pair<core::FilePath, LanguageSymbols>> held_symbols_;
    std::vector<PaletteReference> palette_symbols_;
    // 最後に届いたクイックフィックスの答え（#2005・次の答えまで `=` の一覧に出す）。候補の command
    // は actions の位置。今の一覧で候補を作ったか（一覧を開くたびに戻す）。
    std::optional<LanguageCodeActions> held_code_actions_;
    bool code_actions_listed_ = false;
    // 参照の答えを頼んだ所の 1 行（#1958 の決め 3）。参照の控えと一緒に置いて捨てる。
    std::optional<core::DisplayText> held_references_subject_;
    // 状態を見るだけの一覧（#2193 の段 2）。今の一覧で候補を作った出どころ（一覧を開くたびに
    // 戻す）と、`:reg {名前…}` の名前の字の列と OS のクリップボードを読むか（`:reg` `:di`
    // が置き、レジスタの候補を作るときに使って消す。Ctrl+P で `"` を打った一覧は全部の名前で
    // クリップボードを読まない）。
    std::vector<core::PaletteScope> view_lines_listed_;
    std::optional<std::string> register_names_;
    bool register_clipboard_ = false;
    // Nib がステータスに出した知らせの履歴（`:mes`・古い順・上限は Vim の 200）と、最後に集めた
    // 知らせ（同じ知らせを意図ごとに数え直さない・begin_intent が知らせを消すときに戻す）。
    std::deque<core::DisplayText> message_history_;
    std::optional<core::DisplayText> message_seen_;
    // 今の一覧で参照・記号の候補を作ったか・`%` で頼み直したか（一覧を開くたびに戻す・#1958）。
    bool references_listed_ = false;
    bool symbols_listed_ = false;
    bool symbols_asked_ = false;
    // 出ている引数の情報の札と、手で頼んだ答えを待っているか（#1959）。
    std::optional<SignatureTip> signature_tip_;
    bool signature_invoked_ = false;
    // 参照と記号の当たりを作った数（試験が読む・#1958 のレビュー R1 の契約）。
    std::size_t listed_hits_made_ = 0;
    // showcmd の VISUAL の大きさの覚えと数えた回数（#2356 のレビュー）。shown_visual_size
    // だけが書く。
    std::optional<ShownSizeMemo> shown_size_;
    std::size_t shown_sizes_counted_ = 0;
    // 面の上で押した行の節の経路（決定 4・ADR 0056 の決定 9）。離したときに同じ節かを比べて消す。
    // 「…」の行と行の外を押したときは値なし（離しても何もしない）。
    std::optional<core::FilePath> explorer_pressed_;
    // 直前の 1 回のクリックが効いた節の経路（決定 4 の改め #1388）。ダブルクリックの 2 打目は画面の
    // 行を引き直さずにこの節として扱い、2 回読まず・2 回開閉しない。消すのは次の押し・2 打目・
    // 面のマウス以外の使う人の操作（apply の入口の 1 か所）・面を消す / ルートを替える
    // （sync_explorer）。
    std::optional<core::FilePath> explorer_clicked_;
    // 境をドラッグしている間の面の幅（DIP・ADR 0162 の追補 D78）。設定には離したときにだけ書く。
    std::optional<std::int32_t> explorer_dragged_;
    // 字体の一覧（#597・D58）。補完が求めた最初の 1 回だけ読み、読めなくても再読しない。
    std::optional<core::FontFamilies> font_families_;
    // 見せる設定の覚え（previewed_settings）とその鍵（焦点の候補の命令・焦点が生成した字の値の
    // 候補か・作ったときの保存した設定）。字体の一覧を読んだかは鍵に要らない（生成した字体の候補に
    // 焦点があるのは一覧を読んだ後だけ）。
    std::optional<core::EditorSettings> previewed_;
    std::optional<std::string> preview_focus_;
    bool preview_font_ = false;
    std::optional<core::EditorSettings> preview_base_;
    // プレビューの券（ADR 0155 の決定 6）。要求ごとに 1 つ進み、閉じて開き直しても戻さない
    // （閉じる前の要求の結果を開き直した後の券と取り違えない）。
    std::uint64_t preview_tickets_ = 0;
    // プレビューの画像の券（ADR 0155 の追補 50）。画像の要求ごとに 1 つ進み、戻さない。
    std::uint64_t preview_image_tickets_ = 0;
    // 画像の口に頼んで結果をまだ引いていない券（追補 51・高々 1 つ）。文書が替わっても結果を引くま
    // で次を頼まない（ワーカーを待たせるのは最大 1 枚の復号の時間）。
    std::optional<std::uint64_t> preview_image_pending_;
    // 読みの port の券（ADR 0159 の決定 5）。プロセスで 1 つの通し番号で、頼むたびに進む。
    std::uint64_t read_tickets_ = 0;
    // 揃ったがまだ採っていない読みの結果（ADR 0159 の追補 2）。歩き・入力行・面の最中は留め、
    // 終わりの意図で頼んだ順に採る。
    std::vector<DocumentReadFinished> arrived_reads_;
    // 外の変更の確かめ（ADR 0202 の段 2）。印の確かめの券（頼むたびに進む）・今の確かめ（答えを
    // 引くまで値あり・新しい確かめで置き換える）・中身の比べの読み（券は read_tickets_ から取る）・
    // 届いたがまだ採っていない比べの読み（reads_held の間は留める）。
    std::uint64_t outside_tickets_ = 0;
    std::optional<OutsideCheck> outside_check_;
    std::vector<OutsideRead> outside_reads_;
    std::vector<DocumentReadFinished> outside_arrived_;
    // 読んでいる間に変わった（changed_while_reading の）タブ（追補 4）。このタブの比べの読みは頼み
    // 直さず unverified のまま残す。外すのは次の確かめを頼んだとき（前面化・:checktime・操作）と、
    // ほかの unverified のタブの比べの読みを頼むときだけ。ほかのタブへ移っただけでは外さない。
    std::optional<AutosaveId> outside_rest_;
    // 見ているタブの外の変更の問いに答えた道が書けなかった・読み直せなかった理由（#2202 の
    // レビュー 3）。すべてのタブを書く続き（rest）が、答えの後も未保存のタブの文に使って消す。
    // 答えの意図の入口で消し、失敗したときだけ置く。
    std::optional<TabMissReason> answer_miss_;
    // 起動の復元で見ていたタブが裏の読みになったとき仮に残した無題と、使った順の順位（追補 1）。
    // そのタブへ切り替えたときに無題を外して順位を当てる。
    std::optional<AutosaveId> restore_untitled_;
    // 裏の読みが揃ったときに切り替える先（ADR 0159 の追補 1・6）。最後に SwitchTab・起動の復元・
    // 閉じた後の隣・枠の移りで指されて裏の読みになったタブ。文書が替わると（leave_document）消え、
    // 歩きで飛ばしたタブは入らない。
    std::optional<AutosaveId> reach_wanted_;
    std::vector<std::size_t> restore_ranks_;
    // 前の frame の本文の先頭行（決定 7）。frame だけが読み書きする。
    std::optional<core::LineNumber> preview_body_top_;
    // 全面の間に Vim の `g` を受けて次の鍵を待っているか（`gg` `gt` `gT`・ADR 0155 の改訂 17）。
    // 読み書きは route_full_preview の 1 か所。
    bool preview_vim_g_ = false;
    // 起動画面（ADR 0172）。最初の frame を出したか（以後だけ鍵を受ける）・前の意図の出口で
    // 出ていたか・読みが走っているか（届くまで 1 本）・前の読みの後に履歴かブックマークを書いたか
    // （最初は立てておく・追補 25）・読んだ履歴とブックマーク（次に届くまで持つ）・選んだ行（追補
    // 2026-11-11 の 5・条件が偽になったら消す）。読み書きは EditorControllerStartScreen.cpp の群
    // だけ（印を立てるのは mark_start_lists_stale）。
    bool first_frame_presented_ = false;
    bool start_screen_was_shown_ = false;
    bool start_lists_reading_ = false;
    bool start_lists_stale_ = true;
    std::optional<StartLists> start_lists_;
    // 読みを頼んだ後に履歴から外した path（届いた列から外す・届いたら捨てる・#1495）。
    std::vector<core::FilePath> start_forgotten_;
    std::optional<std::size_t> start_selection_;
    // 開いている右クリックのメニュー（ADR 0078 の追補 #1051 / #1790）。
    std::optional<ContextMenuOpen> context_menu_;
    // LinkOpenPort に頼んで結果をまだ引いていない数（#1869 の段 L2）。
    std::size_t link_opens_pending_ = 0;
    // 開いている補完の面と、面の通し番号（ADR 0190 の決定 1・5）。
    std::optional<CompletionSession> completion_;
    // 補完の面で選んでいる行の説明の欄の覚え（#2337）: 整えた元の候補の写しと、整えたときの文書の
    // 言語と表示言語と、整えた字の列（無ければ
    // nullptr）。選んでいる行が変わったときだけ frame を作るときの settle_completion_note が 1
    // 件だけ整え直す。
    std::optional<std::pair<core::CompletionEntry, std::shared_ptr<const core::CompletionNoteText>>>
        completion_note_;
    std::pair<core::Language, core::DisplayLanguage> completion_note_languages_{
        core::Language::plain, core::DisplayLanguage::japanese};
    std::size_t completion_notes_made_ = 0;
    mutable std::size_t markup_place_lexes_ = 0;
    // 穴埋めの途中の状態（ADR 0200 の 2026-12-11 の追補・#2258）。
    std::optional<SnippetSession> snippet_;
    // 補完の追加の編集つきの確定を当てている間だけ真（follow_snippet が編集 1 つずつ写す・#2266）。
    bool snippet_follows_pieces_ = false;
    // 自動で開いた面の行を確定するために engine
    // へ移している間だけ真（字を消す追加の編集を持つ候補も 列に残し、面の行と engine
    // の列の位置を揃える・#2269）。
    bool auto_row_committing_ = false;
    // 自分で登録するスニペット（ADR 0205）。読んだ列（1 つも無ければ nullptr・面は同じ列を借りて
    // 持つ）、読みを頼んだか・届くのを待っているか・届いた後にもう 1 回読むか、読み直しの操作で
    // 頼んだか、フォルダを開く頼みで結果をまだ採っていない数。
    std::shared_ptr<const std::vector<core::UserSnippet>> user_snippets_;
    bool user_snippets_requested_ = false;
    bool user_snippets_reading_ = false;
    bool user_snippets_again_ = false;
    bool user_snippets_reloading_ = false;
    std::size_t snippet_folder_opens_ = 0;
    // 文字の掴み（#2186 の段 1）。選択の上で押してから離す・やめるまでの間だけ値を持つ。
    std::optional<TextDrag> text_drag_;
    std::uint64_t completion_sessions_ = 0;
    // 開いている設定の面（ADR 0170 の 2026-11-18 の追補 2）。
    std::optional<SettingsOpen> settings_;
    // 開いている鍵の問いの面と、この起動で聞いた印（保存しない・ADR 0210 の決定 5）。
    std::optional<VimKeysQuestion> vim_keys_question_;
    bool vim_keys_asked_ = false;
    // 捨てている変換が続いているか（知らせは始まりの 1 回だけ）。
    bool dropped_composition_ = false;
    // 言語サーバーの探し（#1945）。頼んで結果をまだ採っていないか・表の行ごとに最初に見つかった
    // 候補（候補の添字と見つかった物・値なしは見つからない）。まだ 1 度も届いていなければ値なし。
    bool language_server_search_reading_ = false;
    std::optional<std::vector<std::optional<std::pair<std::size_t, FoundLanguageServer>>>>
        found_language_servers_;
    // 面を閉じたときの書き込みが失敗し、状態の設定がまだファイルに無い（R1）。書けたとき・窓を
    // 閉じるときの書き直しの後に落とす。
    bool settings_unsaved_ = false;
    // window.v1 の中身（ADR 0199 の決定 3）。構築の中で 1 回だけ読み、読めなければ既定（覚える・
    // 記録なし）。「覚えるか」を切り替えたときに restore を写す。
    WindowMemory window_memory_{};
    // いまの意図の入口（close_settings_before）で面を閉じて書けなかった。同じ意図の中の
    // retry_unsaved_settings を飛ばす（書き込みは 1 回だけ・#1835 の再確認 R-b1）。
    bool settings_write_failed_now_ = false;
    // いまの意図の入口で面を閉じた（面が開いていた）。同じ意図は補完の面も hover の札も出さず、
    // 定義の問いも出さない（面どうしの排他・ADR 0190 の決定 5・6 と ADR 0170）。
    bool settings_closed_now_ = false;
    // 失敗がまだ届きうるエクスプローラーで場所を開く頼みの数（#1790・collect の呼び分け）。
    std::size_t reveals_pending_ = 0;
    // ごみ箱へ送る頼みの券と、結果を待っている数（#1014）。
    std::uint64_t trash_tickets_ = 0;
    std::size_t trashes_pending_ = 0;
    // 引いたがまだ片付けていないごみ箱の結果（届いた順・レビュー m-3）。settle_trashes
    // だけが空にする。
    std::vector<TrashOutcome> trash_shelf_;
    // 写している途中の意図の深さと、いちばん外の意図の入口の印（ADR 0137 の追補 #1625）。apply の
    // 入口と出口が整数を書くだけで、例外で抜けると深さは戻らない（落ちたときは「意図の中」と読む）。
    std::size_t intent_depth_ = 0;
    IntentMark intent_mark_;
    // 自動退避の帳面（ADR 0137 の決定 2）。AutosaveTick の道だけが読み書きする。
    AutosaveLedger autosave_ledger_;
    // 「自動退避できませんでした」を出したか。次に成功するまで 2 回目を出さない（決定 4）。
    bool autosave_notified_ = false;
    // 上限を超えて退避しない知らせを出した文書の退避番号（ADR 0159 の決定 7・L-4）。番号は再利用
    // されないので文書ごとに 1 回。
    std::vector<AutosaveId> autosave_oversized_;
    // 起動の問いの間だけ持つ残骸の列（決定 6）。autosave_remnants() が置き、答えの意図が空にする。
    std::vector<AutosaveRemnant> autosave_remnants_;
    // 枠の側ごとの構文の状態の覚え（ADR 0156 の決定 9・first と second の 2 つ）。frame だけが
    // 読み書きする。
    std::optional<SyntaxStateCache> first_syntax_;
    std::optional<SyntaxStateCache> second_syntax_;
    // ミニマップの窓の行の塊（ADR 0171 の決定 4）と設定の値（決定 1）。minimap_shown_ を置くのは
    // sync_minimap だけ。
    MinimapCache minimap_;
    bool minimap_shown_ = false;
    // Zen の状態と、続けて打った待ちの無い Esc の数（ADR 0208 の決定 1・7）。保存しない。
    core::ZenMode zen_ = core::ZenMode::off;
    std::uint8_t zen_escapes_ = 0;
    bool zen_escape_repeated_ = false;
    std::optional<ZenCharacterCount> zen_count_;
    // 最後の frame の見えている論理行の数（add_minimap が面の範囲に使った値・決定 5 の追補）と、
    // 面を押したときのその値（ドラッグの間は押したときの値で送り、折り返しで見えている行の数が
    // 変わってもドラッグを単調に保つ）。0 は frame がまだ無い。
    std::size_t minimap_visible_ = 0;
    std::size_t minimap_grab_visible_ = 0;
    // 押したタブと、最後に面が送った位置（先頭の行と画面行・レビュー V-1476 の M-2 と L-6）。
    std::optional<AutosaveId> minimap_grab_tab_;
    std::optional<MinimapAt> minimap_sent_;
    // 言語サーバーの席ごとのつながり（ADR 0160 の決定 5・6・2026-11-20 の追補）。
    // EditorControllerLanguage*.cpp の群だけが読み書きする。
    LanguageServers language_servers_;
    // Vim の `map` の表（ADR 0176 の決定 2）。設定から refresh_key_map だけが作る。
    core::KeyMap key_map_;
    // この意図が頼む待ちのタイマー（EditorDelivery.map_timer）。apply の入口で空に戻し、待ちを
    // 積む・流す所だけが置く。
    std::optional<MapTimer> map_timer_;
    // 窓が非アクティブか（WindowDeactivated で真・使う人の操作の意図で偽）。非アクティブの間に
    // 届いた hover の答えは札にしない（#1843 のレビュー R3）。
    bool window_inactive_ = false;
    // 定義の問いを出したときの選択の起点（答えが届いたときに同じなら跳ぶ・R1）。
    std::optional<core::Offset> definition_anchor_;
    // この意図が頼むタブの札の待ちのタイマー（EditorDelivery.tab_tip_timer・#1789）。apply の
    // 入口で空に戻し、札の段を変える所（帯の hover・合図・入口の消す 1 か所）だけが置く。
    std::optional<TabTipTimer> tab_tip_timer_;
    // 補完の説明の落ち着きの待ち（#2347）。completion_note_timer_ はこの意図が頼むタイマー（入口で
    // 空にし、出口の settle_note_wait だけが置く）、completion_note_seen_ は前の意図の出口で選んで
    // いた行（面の通し番号と項目の JSON・面が無い・選んでいない行は 0 と nullptr）、
    // completion_note_armed_ は待ちを張らせて合図がまだ来ていないこと。
    std::optional<CompletionNoteTimer> completion_note_timer_;
    std::pair<std::uint64_t, std::shared_ptr<const core::JsonValue>> completion_note_seen_{};
    bool completion_note_armed_ = false;
    // 最後に届いたキャレットの動きの進み（ADR 0192 の決定 3）。CaretMotionTick だけが置き、
    // frame が写す。
    core::CaretMotionClock caret_motion_clock_{};
    // 最後に届いた打ったときの粒の時計（ADR 0192 の追補・#1979）。CaretMotionTick だけが置き、frame
    // が写す。
    core::CaretMotionClock caret_sparks_clock_{};
    // 使う人が打った文字が本文に入った打鍵の通し番号（#1979・設定の caret_sparks がオンの間だけ進
    // む）。accept(InsertText) と typed_vim_character の 2 か所だけが進め、frame が写す。
    std::uint32_t typed_serial_ = 0;
    // タイプライターの音（ADR 0211）。
    // typing_sound_ は鳴らす種類（オフか、音の入っていないビルドなら空）。
    // typing_watched_ は粒か音のどちらかがオンか（打った文字の入口が読む 1 つの真偽）。
    // この 2 つは sync_typing_sound だけが置く。
    // typing_cues_ は次の frame の後で鳴らす合図。
    // typing_sound_serial_ と typing_variant_ は打鍵の音の番号の選び。
    // typed_sound_ は engine へ流している鍵。
    // key_repeated_ と key_pressed_at_ は、最後の鍵が押しっぱなしの繰り返しかと、その時刻。
    // typing_sounded_at_ は、打鍵か消しの合図を最後に出した鍵の時刻（D191 の間引き）。
    std::optional<core::TypingSoundKind> typing_sound_;
    bool typing_watched_ = false;
    bool key_repeated_ = false;
    std::uint32_t key_pressed_at_ = 0;
    std::optional<std::uint32_t> typing_sounded_at_;
    TypingSoundCues typing_cues_{};
    // typing_sound_answer_ は port の最後の答えで、typing_sound_asked_ は前の 30
    // 秒の合図の後に鳴らし たい打鍵があったか（どちらも作り直しを頼むかを決める）。
    // typing_sound_introduced_ は使う人が今オンにしたか種類を選んだ後の、準備の答えの待ち
    // （値は鳴らして聞かせるか）。
    TypingSoundState typing_sound_answer_ = TypingSoundState::preparing;
    bool typing_sound_asked_ = false;
    std::optional<bool> typing_sound_introduced_;
    std::uint32_t typing_sound_serial_ = 0;
    std::optional<std::uint8_t> typing_variant_;
    std::optional<TypedVimSound> typed_sound_;
    // 起動画面の遊びの演出の覚え（ADR 0203 の決定 1・3）。idle_wait_ は放置の数え、idle_play_ は
    // 演出の 1 回（最中と戻りの間だけ値）、idle_last_kind_ は前の回の案（同じ案を 2 回続けない・
    // 段 2）、idle_play_serial_ は始まるたびに進む番号、idle_ground_
    // は 前の意図の出口で「数える場面」だったか、idle_play_timer_ はこの意図が頼むタイマー（出口の
    // settle_idle_play だけが置く・EditorDelivery.idle_play_timer）。
    core::IdleWait idle_wait_{};
    std::optional<core::IdlePlayRun> idle_play_;
    std::optional<core::IdlePlayKind> idle_last_kind_;
    std::uint32_t idle_play_serial_ = 0;
    bool idle_ground_ = false;
    std::optional<IdlePlayTimer> idle_play_timer_;
};
} // namespace nenenib::application
