cmake_minimum_required(VERSION 3.31)
# 版はここが唯一の出どころ（Phase 4 で manifest / VERSIONINFO がこれを受け取る）。
# C は third_party の外部コード（md4c・ADR 0151）のためだけに有効にする。
project(NeNeNib VERSION 1.5.0 LANGUAGES C CXX)

# manifest（PMv2 DPI・版）と VERSIONINFO は project(... VERSION) からだけ導く。
# 固定の manifest と版リテラルは CNF-007（eng/conformance.py の version_metadata_checks）が拒否する。
set(NENENIB_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${NENENIB_GENERATED_DIR}")
configure_file(src/app/NeNeNib.manifest.in "${NENENIB_GENERATED_DIR}/NeNeNib.manifest" @ONLY)
configure_file(src/app/NeNeNibVersion.h.in "${NENENIB_GENERATED_DIR}/NeNeNibVersion.h" @ONLY)
set(NENENIB_MANIFEST "${NENENIB_GENERATED_DIR}/NeNeNib.manifest")

# コンパイラは clang-cl ただ 1 つ（ADR 0003）。MSVC の toolset はリンカ・SDK・rc のためだけに入る。
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    message(FATAL_ERROR "QLT-011: this gate requires the pinned clang-cl compiler (CXX=clang-cl)")
endif()
if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
    message(FATAL_ERROR "QLT-011: this gate requires the pinned clang-cl compiler (CC=clang-cl)")
endif()

# CMake 3.31 は clang-cl に -clang:-std=c++23 を渡す（Phase 0 CM1）。
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# CRT は常に /MT。Debug でも -MTd にしない（ASan が Debug CRT を支持しない・A1）。実行時依存 0（R1）。
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
# CMake の既定は user32 / gdi32 / advapi32 等を全 target に結ぶので、platformLibraries（ARC-002）を
# 物理的な制約にするため kernel32 だけに絞る。OS ライブラリは nenenib_system_link でだけ足す。
set(CMAKE_CXX_STANDARD_LIBRARIES "kernel32.lib")

include(eng/targets.cmake)
# clang-tidy の cl ドライバは compile line の /clang: と /EHsc を落とすので、言語標準と例外の設定は extra-arg で
# 製品と同じものを渡す（NeNe Folio ADR 0003 の穴・/EHsc は #817）。tests/build/ToolchainSmoke.cpp は
# C++23 専用構文だけで書いてあるので、tidy が C++17 で動いたらそこで落ちる。設定が在ることではなく、
# 落ちることが検査である。
find_program(NENETIDY clang-tidy REQUIRED)
# 既定はオン（手元のゲート eng/check.ps1 はコンパイルと同時に掛ける）。オフにするのは CI の build-and-test だけで、
# 同じ CI の tidy の job がオンの configure から CMake の書いた tidy の行を全部拾って回す（eng/tidy-shards.py・
# ADR 0136 の 2026-12-18 の追補・#2393）。
option(NENENIB_CLANG_TIDY "Run clang-tidy with every C++ compile (CI runs the same lines in its tidy job)" ON)
if(NENENIB_CLANG_TIDY)
    set(CMAKE_CXX_CLANG_TIDY "${NENETIDY};--config-file=${CMAKE_SOURCE_DIR}/.clang-tidy;--extra-arg=/clang:-std=c++${CMAKE_CXX_STANDARD};--extra-arg=/EHsc")
endif()

enable_testing()
nenenib_target(toolchain_smoke verification EXECUTABLE tests/build/ToolchainSmoke.cpp)
add_test(NAME toolchain_smoke COMMAND toolchain_smoke)

# Markdown の parser（ADR 0151・FR-007）。上流のバイト列のまま置き、SHA-256 は CNF-013 が照合する。
nenenib_third_party_target(nenenib_md4c third_party_md4c third_party/md4c/md4c.c)

# Phase 3 の縦切り（Issue #3 / ADR 0007）。5 層に正典の経路を 1 本ずつ置く。
nenenib_target(nenenib_core core STATIC
    src/core/AppIdentity.cpp src/core/ThemeName.cpp src/core/ThemeDocument.cpp src/core/ThemeChoice.cpp
    src/core/ThemeCatalog.cpp src/core/ThemeLookupFailure.cpp src/core/ExEvaluationFailure.cpp
    src/core/BookmarkKey.cpp src/core/BodyLayout.cpp src/core/PaneLayouts.cpp src/core/ZenLayout.cpp src/core/CharacterCount.cpp src/core/EditAdjust.cpp src/core/PaneOffsets.cpp src/core/CaretMove.cpp src/core/ClipboardText.cpp src/core/CommandLayout.cpp
    src/core/CommandLine.cpp src/core/FontFamilies.cpp src/core/CommandChoice.cpp src/core/SubsequenceScore.cpp src/core/CommandPalette.cpp src/core/PaletteMarks.cpp src/core/Composition.cpp
    src/core/BytesReservation.cpp src/core/DetectedText.cpp src/core/DisplayLine.cpp src/core/DisplayText.cpp src/core/EditorSettings.cpp src/core/FeatureCosts.cpp src/core/SettingsRows.cpp src/core/SettingsChoices.cpp src/core/SettingsPanel.cpp src/core/VimKeysPanel.cpp src/core/ExplorerLayout.cpp src/core/ExplorerMark.cpp src/core/Minimap.cpp src/core/MinimapLayout.cpp src/core/ExplorerTree.cpp src/core/ExMapCommand.cpp src/core/ExCommandAddress.cpp src/core/ExRange.cpp src/core/ExResult.cpp src/core/ExSetCommand.cpp src/core/ExTableOption.cpp src/core/VimOptions.cpp src/core/ExReloadCommand.cpp src/core/ReloadSpan.cpp src/core/ExSubstituteCommand.cpp src/core/ExLineCommand.cpp src/core/ExSortCommand.cpp src/core/FontSize.cpp src/core/FontValueCandidates.cpp src/core/ExDelmarksCommand.cpp src/core/ExViewCommand.cpp src/core/ExTabCommand.cpp src/core/ExSplitCommand.cpp src/core/ExDocumentPath.cpp src/core/TabMove.cpp
    src/core/EditHistory.cpp src/core/EditTrace.cpp src/core/FileFolder.cpp src/core/LspRootMarkers.cpp src/core/FilePath.cpp src/core/InputText.cpp src/core/InputHistory.cpp
    src/core/DateTimeText.cpp src/core/EmmetEscape.cpp src/core/EmmetExpand.cpp src/core/EmmetExtract.cpp src/core/EmmetField.cpp src/core/EmmetHref.cpp src/core/EmmetParse.cpp src/core/EmmetRender.cpp src/core/EmmetResolve.cpp src/core/EmmetSnippets.cpp src/core/EmmetTags.cpp src/core/EmmetTab.cpp src/core/EmmetWrap.cpp src/core/MarkupTagScan.cpp src/core/ClosingTag.cpp src/core/ClosingTagVimKeys.cpp src/core/PrintPages.cpp src/core/KeyChord.cpp src/core/KeyMap.cpp src/core/ModeLabel.cpp src/core/OperationBindings.cpp src/core/OperationGuide.cpp src/core/OperationGuideLayout.cpp src/core/StartScreen.cpp src/core/StartScreenLayout.cpp src/core/StartPress.cpp src/core/OperationTexts.cpp src/core/OrdinaryCharacterBoundary.cpp src/core/OrdinaryWordBoundary.cpp src/core/Palette.cpp src/core/PaletteLayout.cpp src/core/ContextMenu.cpp src/core/FinderPreview.cpp src/core/CaretGlide.cpp src/core/CaretSparks.cpp src/core/TypingSounds.cpp src/core/IdlePlay.cpp src/core/IdlePlayPen.cpp src/core/IdlePlayInk.cpp src/core/IdlePlayUnravel.cpp src/core/IdlePlayParts.cpp src/core/IdlePlayChoice.cpp src/core/IdlePlayScenes.cpp src/core/PaneResizeStep.cpp src/core/PaneEmphasis.cpp src/core/BodyFocusFacts.cpp src/core/IndentGuide.cpp src/core/Retab.cpp src/core/OrdinaryIndent.cpp src/core/ExFeatureOptions.cpp src/core/Invisibles.cpp src/core/BracketDepth.cpp src/core/ExWindowOptions.cpp src/core/ExWhichWrapOption.cpp src/core/ExNumberValue.cpp src/core/ExSetText.cpp src/core/ExSettingsOf.cpp src/core/ClosestName.cpp src/core/NibrcLines.cpp src/core/NibrcOptions.cpp src/core/Nibrc.cpp src/core/NibrcProblemText.cpp src/core/NibrcMapLines.cpp src/core/NibrcRewrite.cpp
    src/core/NewlineIndex.cpp src/core/ScrollBounds.cpp src/core/GutterLabels.cpp src/core/SearchLine.cpp
    src/core/LiteralPattern.cpp src/core/ProjectSearchRules.cpp src/core/ProjectQuery.cpp src/core/ProjectHits.cpp src/core/ProjectHitRows.cpp src/core/GoToLineInput.cpp src/core/SubstituteAll.cpp src/core/SubstituteReplacement.cpp src/core/ShellRegistration.cpp src/core/WslPlaces.cpp
    src/core/StatusBarLayout.cpp src/core/StatusItems.cpp src/core/LineEndingConversion.cpp
    src/core/TabDestination.cpp src/core/TabKeyTable.cpp src/core/TabRecency.cpp src/core/TabTip.cpp src/core/HoverTip.cpp src/core/TabTitle.cpp src/core/TextBuffer.cpp src/core/TextEncoding.cpp
    src/core/TitleBarLayout.cpp src/core/WindowFit.cpp src/core/UnlistedExtensions.cpp src/core/Utf16.cpp src/core/Utf8.cpp
    src/core/VimBlockRange.cpp src/core/VimCaret.cpp src/core/VimCase.cpp src/core/VimCharacterBoundary.cpp src/core/VimClipboardText.cpp src/core/VimJumpLists.cpp src/core/VimKeyTable.cpp src/core/VimMarkEdits.cpp src/core/VimMarkList.cpp src/core/VimViewLines.cpp src/core/VimMatchingPair.cpp src/core/VimNumber.cpp src/core/VimPattern.cpp src/core/VimPatternCapture.cpp src/core/VimPatternCompiler.cpp src/core/VimPatternEvaluation.cpp src/core/VimPatternMachine.cpp src/core/VimPatternTrace.cpp src/core/VimRegisterSnapshot.cpp src/core/VimRegisterText.cpp src/core/VimKeyNotation.cpp src/core/VimLineColumns.cpp
    src/core/VimSearch.cpp src/core/VimSearchNotice.cpp src/core/VimSearchObject.cpp src/core/VimSearchWalk.cpp src/core/VimSearchSnapshot.cpp src/core/VimSearchCommand.cpp src/core/VimSearchLanding.cpp src/core/VimTypedSearch.cpp src/core/VimMatchCycle.cpp src/core/VimCharacterStep.cpp src/core/VimRecordedKeys.cpp
    src/core/EasyMotion.cpp src/core/VimStepEasyMotion.cpp
    src/core/VimStep.cpp src/core/VimStepBlock.cpp src/core/VimStepChange.cpp src/core/VimStepComment.cpp src/core/VimStepCompletion.cpp src/core/VimStepDetail.cpp src/core/VimStepIndent.cpp src/core/VimStepInsert.cpp src/core/VimStepMotions.cpp src/core/VimStepOperators.cpp src/core/VimStepPut.cpp
    src/core/VimStepRanges.cpp src/core/VimStepRecording.cpp src/core/VimStepReplace.cpp src/core/VimStepRestart.cpp src/core/VimStepSearch.cpp src/core/VimStepSoftTab.cpp src/core/VimStepSubstitute.cpp src/core/VimStepSubstituteConfirm.cpp src/core/VimStepExLines.cpp src/core/VimStepExLineMoves.cpp src/core/VimStepRetab.cpp src/core/VimStepAlign.cpp src/core/VimStepSort.cpp src/core/VimStepExPlaces.cpp src/core/VimStepExLocation.cpp src/core/VimStepTextObjects.cpp src/core/VimStepVisual.cpp src/core/VimStepNumbers.cpp src/core/VimShownCommand.cpp
    src/core/VimScreenGeometry.cpp src/core/VimCursorCorrect.cpp src/core/VimScreenLine.cpp src/core/VimToplineUpdate.cpp src/core/VimScreenRows.cpp src/core/VimHorizontalScroll.cpp
    src/core/VimTextObjectRange.cpp src/core/VimParagraphObject.cpp src/core/VimParagraphStart.cpp src/core/VimSentenceObject.cpp src/core/VimTagObject.cpp
    src/core/VimVisualRange.cpp src/core/VimVisualReselect.cpp
    src/core/VimWordMotion.cpp src/core/VimKeywordRuns.cpp src/core/WordTable.cpp src/core/CompletionCandidates.cpp src/core/QuickSuggest.cpp src/core/CompletionEntries.cpp src/core/CompletionFuzzy.cpp src/core/CompletionKinds.cpp src/core/CompletionFace.cpp src/core/CompletionNote.cpp src/core/CompletionNoteTexts.cpp src/core/VirtualColumn.cpp src/core/VirtualColumnIndex.cpp
    src/core/Grid.cpp src/core/GiantLine.cpp src/core/DisplayFormLabel.cpp src/core/SaveQuestionText.cpp src/core/LanguageTable.cpp src/core/CommentTokens.cpp src/core/CommentToggle.cpp src/core/EditsFit.cpp src/core/CompletionEdits.cpp src/core/TextDropping.cpp
    src/core/ResolvedLanguage.cpp src/core/UiTexts.cpp
    src/core/DisplayLanguageNames.cpp src/core/QuantityText.cpp
    src/core/Lexer.cpp src/core/LexCpp.cpp src/core/LexCursor.cpp
    src/core/MarkdownParse.cpp src/core/MarkdownBuilder.cpp src/core/MarkdownEntity.cpp src/core/PreviewSelectionText.cpp src/core/PreviewTableCell.cpp src/core/PreviewTableScroll.cpp src/core/MarkdownAlert.cpp src/core/PreviewCodeColors.cpp
    src/core/ImageFormat.cpp src/core/ImageGeometry.cpp src/core/LocalReference.cpp src/core/UriScheme.cpp src/core/LinkDestination.cpp src/core/DeviceName.cpp src/core/EntryName.cpp src/core/LinkCard.cpp src/core/HeadingSlug.cpp
    src/core/HtmlAttribute.cpp src/core/HtmlMarkdownWriter.cpp src/core/HtmlToMarkdown.cpp
    src/core/Lexer.cpp src/core/LexCpp.cpp src/core/LexCursor.cpp src/core/LexJson.cpp src/core/LexPython.cpp src/core/LexMarkdown.cpp src/core/LexJavaScript.cpp src/core/LexHtml.cpp src/core/LexCss.cpp src/core/LexYaml.cpp src/core/LexToml.cpp src/core/LexGdscript.cpp src/core/LexIni.cpp src/core/LexCsharp.cpp src/core/LexRust.cpp src/core/LexGo.cpp src/core/LexPhp.cpp src/core/LexSql.cpp src/core/LexLua.cpp src/core/LexDockerfile.cpp src/core/LexPowershell.cpp src/core/LexShell.cpp src/core/LexCmake.cpp src/core/LexVisualBasic.cpp src/core/SyntaxColor.cpp
    src/core/JsonNumber.cpp src/core/JsonValue.cpp src/core/JsonParse.cpp src/core/JsonWrite.cpp
    src/core/LspFrames.cpp src/core/LspMessages.cpp src/core/LspPosition.cpp src/core/LspLanguageId.cpp
    src/core/KnownLanguageServers.cpp
    src/core/LspDiagnostics.cpp src/core/DiagnosticEdits.cpp src/core/DiagnosticCounts.cpp
    src/core/LspJsonRead.cpp src/core/LspPositionJson.cpp src/core/LspAnswers.cpp src/core/LspSymbols.cpp src/core/LspSignatureHelp.cpp src/core/LspFormatting.cpp src/core/LspWorkspaceEdits.cpp src/core/LspRename.cpp src/core/LspCodeActions.cpp src/core/LspSnippet.cpp src/core/SnippetFields.cpp src/core/JsoncText.cpp src/core/UserSnippetRead.cpp src/core/FileUri.cpp src/core/FileUrl.cpp src/core/PercentDecoding.cpp
    src/core/NoticeLine.cpp src/core/DiagnosticNotice.cpp src/core/DiagnosticJump.cpp src/core/LspShowMessage.cpp src/core/DiagnosticColor.cpp
    src/core/LspProgress.cpp src/core/ServerLogLine.cpp)
# 版を core へ渡すのはこの 1 行だけ（AppIdentity.cpp の翻訳単位だけ・D90・#1677・CNF-007 が照合する）。
set_source_files_properties(src/core/AppIdentity.cpp PROPERTIES
    COMPILE_DEFINITIONS "NENENIB_APP_VERSION=\"${PROJECT_VERSION}\"")
# core の parse_markdown（#765）だけが md4c を呼ぶ。md4c.h を include するのは src/core/MarkdownParse.cpp の 1 か所（CNF-009）。
nenenib_link(nenenib_core nenenib_md4c)

nenenib_target(nenenib_application application STATIC
    src/application/SettingsIssue.cpp src/application/CommandInput.cpp src/application/EditorController.cpp src/application/EditorState.cpp
    src/application/FindState.cpp src/application/MatchParen.cpp src/application/IndentGuideLines.cpp src/application/InvisibleLines.cpp src/application/MinimapCache.cpp src/application/EditorControllerMinimap.cpp
    src/application/FileBookmarkEdit.cpp src/application/FileHistoryEdit.cpp src/application/ImeStance.cpp src/application/ExitPlan.cpp src/application/RenderStep.cpp
    src/application/LineSpanEvaluation.cpp src/application/ComposedLine.cpp src/application/VisualTextView.cpp src/application/GiantLineWindow.cpp src/application/EditorControllerView.cpp
    src/application/EditorControllerEditing.cpp src/application/EditorControllerComment.cpp src/application/EditorControllerTextDrag.cpp src/application/EditorControllerVim.cpp src/application/EditorControllerDocuments.cpp src/application/EditorControllerOutsideChanges.cpp
    src/application/EditorControllerOutsideChecks.cpp src/application/EditorControllerWriteTabs.cpp src/application/DiskVerdictRule.cpp
    src/application/EditorControllerTabs.cpp src/application/EditorControllerTabEx.cpp src/application/EditorControllerCommand.cpp src/application/EditorControllerPalette.cpp src/application/EditorControllerWindow.cpp src/application/EditorControllerZen.cpp src/application/EditorControllerTypingSound.cpp src/application/EditorControllerProjectSearch.cpp src/application/EditorControllerFinderPreview.cpp src/application/PreviewLines.cpp
    src/application/EditorControllerAutosave.cpp src/application/EditorControllerPreview.cpp src/application/PreviewAnchoredBlock.cpp src/application/EditorControllerDetail.cpp
    src/application/PreviewImages.cpp
    src/application/EditorControllerExplorer.cpp src/application/EditorControllerExplorerKeys.cpp src/application/EditorControllerExplorerFiles.cpp src/application/EditorControllerShell.cpp src/application/EditorControllerContextMenu.cpp src/application/EditorControllerLinkCard.cpp src/application/EditorControllerSettings.cpp src/application/EditorControllerVimKeys.cpp src/application/EditorControllerCompletion.cpp src/application/EditorControllerQuickSuggest.cpp src/application/EditorControllerClosingTag.cpp src/application/CompletionGhost.cpp src/application/EditorControllerTabMenu.cpp src/application/EditorControllerStartScreen.cpp src/application/EditorControllerNibrc.cpp src/application/EditorControllerIdlePlay.cpp src/application/EditorControllerEasyMotion.cpp src/application/EasyMotionLabels.cpp
    src/application/DisplayQuestion.cpp src/application/GridCells.cpp src/application/GridLineRows.cpp
    src/application/AutosavePlan.cpp src/application/PasteKind.cpp src/application/VimEndOfLine.cpp
    src/application/AutosavePlan.cpp src/application/SyntaxLines.cpp src/application/DocumentDecoding.cpp src/application/SavedText.cpp
    src/application/EditorControllerLanguageServer.cpp src/application/EditorControllerLanguageRoots.cpp src/application/ServerCommand.cpp
    src/application/LanguageServerLog.cpp
    src/application/EditorControllerLanguageDocuments.cpp src/application/DocumentUri.cpp
    src/application/EditorControllerLanguageRequests.cpp src/application/InsertCompletion.cpp
    src/application/EditorControllerLanguageQueries.cpp
    src/application/EditorControllerDiagnostics.cpp
    src/application/EditorControllerMarks.cpp
    src/application/EditorControllerVimLists.cpp
    src/application/EditorControllerLanguageServerRows.cpp
    src/application/EditorControllerReferences.cpp src/application/EditorControllerSignature.cpp
    src/application/EditorControllerFormatting.cpp src/application/UnitTrace.cpp src/application/EditorControllerRetab.cpp src/application/EditorControllerIndent.cpp src/application/EditorControllerSnippet.cpp src/application/EditorControllerUserSnippet.cpp src/application/EditorControllerAdditionalEdits.cpp src/application/EditorControllerCompletionResolve.cpp
    src/application/EditorControllerRename.cpp src/application/EditorControllerWorkspaceEdit.cpp
    src/application/EditorControllerCodeActions.cpp
    src/application/DiagnosticLines.cpp src/application/LastResortPlan.cpp)
nenenib_link(nenenib_application nenenib_core)

nenenib_target(nib_tests unit_tests EXECUTABLE
    tests/unit/NibTests.cpp
    tests/unit/TestSupport.cpp
    tests/unit/VimTestSupport.cpp
    tests/unit/DetectedTextTests.cpp
    tests/unit/CoreTests.cpp
    tests/unit/NewlineIndexTests.cpp
    tests/unit/VirtualColumnIndexTests.cpp
    tests/unit/GridLineTests.cpp
    tests/unit/Utf16Tests.cpp
    tests/unit/Utf8ValidationTests.cpp
    tests/unit/VimRecordedKeysTests.cpp
    tests/unit/ApplicationTests.cpp
    tests/unit/WrappedViewTests.cpp
    tests/unit/EdgeArrowTests.cpp
    tests/unit/SelectionArrowTests.cpp
    tests/unit/VimWrappedTests.cpp
    tests/unit/EditorDeliveryTests.cpp
    tests/unit/VimEngineTests.cpp
    tests/unit/DisplayLineTests.cpp
    tests/unit/VimDotTests.cpp
    tests/unit/VimRegisterSnapshotTests.cpp
    tests/unit/VimMacroTests.cpp
    tests/unit/VimRandomKeyTests.cpp
    tests/unit/ExRandomInputTests.cpp
    tests/unit/InputLineLimitTests.cpp
    tests/unit/ProjectSearchTests.cpp
    tests/unit/ProjectSearchControllerTests.cpp
    tests/unit/FinderLayoutTests.cpp
    tests/unit/FinderPreviewTests.cpp
    tests/unit/CommandLineEditTests.cpp
    tests/unit/CommandLineKeysTests.cpp
    tests/unit/VimRepeatExTests.cpp
    tests/unit/VimReadOnlyRegisterTests.cpp
    tests/unit/InputLinePropertyTests.cpp
    tests/unit/VimWindowTests.cpp
    tests/unit/VimClipboardTests.cpp
    tests/unit/VimSearchTests.cpp
    tests/unit/VimSearchSnapshotTests.cpp
    tests/unit/VimSearchHighlightTests.cpp
    tests/unit/VimSearchIncrementalTests.cpp
    tests/unit/VimTextObjectTests.cpp
    tests/unit/VimMarkTests.cpp
    tests/unit/VimMarkListTests.cpp
    tests/unit/VimViewListTests.cpp
    tests/unit/VimEasyMotionTests.cpp
    tests/unit/VimEasyMotionInputTests.cpp
    tests/unit/VimReplaceTests.cpp
    tests/unit/VimVisualYankTests.cpp
    tests/unit/VimFixtureTable.cpp
    tests/unit/VimVisualWantedTests.cpp
    tests/unit/VimOpenLineTests.cpp
    tests/unit/VimEndOfLineTests.cpp
    tests/unit/VimOpenLineExternalTests.cpp
    tests/unit/VimOpenLineRecoveryTests.cpp
    tests/unit/VimCharacterSearchTests.cpp
    tests/unit/VimLineJumpTests.cpp
    tests/unit/VimLineJumpRecoveryTests.cpp
    tests/unit/VimVirtualColumnTests.cpp
    tests/unit/VimCharacterBoundaryTests.cpp
    tests/unit/VimExternalCaretTests.cpp
    tests/unit/VimFixtureWindowPathTests.cpp
    tests/unit/VimWindowPathTests.cpp
    tests/unit/VimCaseTests.cpp
    tests/unit/VimChangeMarkTests.cpp
    tests/unit/FoldSavePointTests.cpp
    tests/unit/VimInsertNormalTests.cpp
    tests/unit/VimAutoindentTests.cpp
    tests/unit/VimNumberPropertyTests.cpp
    tests/unit/UserThemeSelectionTests.cpp
    tests/unit/UserThemeValuesTests.cpp
    tests/unit/CommandPaletteTests.cpp
    tests/unit/ExSettingsTests.cpp
    tests/unit/ExCommandNameTests.cpp
    tests/unit/ExSoftTabTests.cpp
    tests/unit/ExWindowRecheckTests.cpp
    tests/unit/ExWhichWrapTests.cpp
    tests/unit/VimViewTests.cpp
    tests/unit/ExFileTests.cpp
    tests/unit/ExDocumentTests.cpp tests/unit/WriteTabsTests.cpp tests/unit/SameFileTests.cpp
    tests/unit/ExWritePathTests.cpp tests/unit/BellTests.cpp tests/unit/TypingSoundTests.cpp tests/unit/ClockTests.cpp tests/unit/EmmetTests.cpp tests/unit/EmmetStopsTests.cpp tests/unit/EmmetVimKeyTests.cpp tests/unit/EmmetTabTests.cpp tests/unit/EmmetJsxTests.cpp tests/unit/EmmetFormTests.cpp tests/unit/EmmetWrapTests.cpp tests/unit/EmmetWrapCommandTests.cpp tests/unit/ClosingTagTests.cpp tests/unit/ClosingTagOrdinaryTests.cpp tests/unit/ClosingTagVimTests.cpp tests/unit/CommentTests.cpp tests/unit/TextDragTests.cpp tests/unit/PrintTests.cpp tests/unit/ShellRegistrationTests.cpp tests/unit/VersionInfoTests.cpp
    tests/unit/OrdinaryCharacterTests.cpp
    tests/unit/OrdinaryWordTests.cpp
    tests/unit/VimVisualBlockTests.cpp
    tests/unit/TabsTests.cpp tests/unit/TabDragTests.cpp
    tests/unit/TabExTests.cpp tests/unit/UnwrittenDocumentTests.cpp
    tests/unit/TabTipTests.cpp
    tests/unit/TabsPropertyTests.cpp
    tests/unit/TransientTabTests.cpp
    tests/unit/TransientTabPropertyTests.cpp
    tests/unit/ExplorerTreeTests.cpp
    tests/unit/ExplorerLayoutTests.cpp
    tests/unit/WslPlacesTests.cpp tests/unit/EntryNameTests.cpp
    tests/unit/ExplorerTests.cpp
    tests/unit/ExplorerFilesTests.cpp
    tests/unit/ExplorerRenameLanguageTests.cpp
    tests/unit/EditingPropertyTests.cpp
    tests/unit/ControllerMixedPropertyTests.cpp
    tests/unit/SavedStatePropertyTests.cpp
    tests/unit/SplitTests.cpp tests/unit/SplitResizeTests.cpp tests/unit/PaneEmphasisTests.cpp tests/unit/ZenTests.cpp
    tests/unit/GutterWidthTests.cpp
    tests/unit/SessionTests.cpp tests/unit/WindowPlacementTests.cpp
    tests/unit/BookmarkTests.cpp tests/unit/FolderBookmarkTests.cpp
    tests/unit/InsertCompletionTests.cpp
    tests/unit/CompletionFaceTests.cpp tests/unit/VimInsertCompletionTests.cpp
    tests/unit/CompletionConfirmTests.cpp
    tests/unit/SnippetStopsTests.cpp tests/unit/AdditionalEditsTests.cpp
    tests/unit/CompletionResolveTests.cpp
    tests/unit/UserSnippetReadTests.cpp tests/unit/UserSnippetFlowTests.cpp
    tests/unit/HistoryTests.cpp
    tests/unit/BackgroundWorkTests.cpp
    tests/unit/OpenAsyncTests.cpp
    tests/unit/AutosaveTests.cpp tests/unit/LastResortTests.cpp
    tests/unit/AutosavePlanPropertyTests.cpp
    tests/unit/AutosaveRestorePropertyTests.cpp
    tests/unit/OperationsTests.cpp
    tests/unit/ContextMenuTests.cpp
    tests/unit/TabMenuTests.cpp
    tests/unit/UiTextsTests.cpp
    tests/unit/NibrcTests.cpp
    tests/unit/SetTableTests.cpp
    tests/unit/NibrcRewriteTests.cpp
    tests/unit/NibrcReviewTests.cpp
    tests/unit/NibrcStartupTests.cpp
    tests/unit/NibrcDiagnosticsTests.cpp
    tests/unit/NibrcSaveTests.cpp
    tests/unit/NibrcWriteBackTests.cpp
    tests/unit/UiLanguageTests.cpp
    tests/unit/FindReplaceTests.cpp tests/unit/ExSubstituteTests.cpp tests/unit/SubstituteConfirmTests.cpp tests/unit/ExLinesTests.cpp tests/unit/ExLinePlacesTests.cpp tests/unit/ExSortTests.cpp tests/unit/ExAddressSearchTests.cpp tests/unit/SearchOffsetTests.cpp tests/unit/VimMatchCycleTests.cpp tests/unit/RetabTests.cpp tests/unit/TabStopTests.cpp tests/unit/VimKeysQuestionTests.cpp tests/unit/BlockPanesTests.cpp tests/unit/OrdinaryIndentTests.cpp tests/unit/MatchParenTests.cpp tests/unit/MinimapTests.cpp
    tests/unit/MinimapPropertyTests.cpp tests/unit/MinimapPointerTests.cpp
    tests/unit/FeatureCostsTests.cpp tests/unit/CaretMotionTests.cpp tests/unit/CaretSparkTests.cpp tests/unit/IdlePlayTests.cpp tests/unit/IndentGuideTests.cpp tests/unit/IndentGuidePathTests.cpp tests/unit/InvisiblesTests.cpp tests/unit/BracketColorsTests.cpp tests/unit/OutsideChangesTests.cpp tests/unit/OutsideChecksTests.cpp tests/unit/ReloadFinishTests.cpp tests/unit/ReloadSpanPropertyTests.cpp tests/unit/GhostTextTests.cpp tests/unit/GhostTextCasesTests.cpp tests/unit/QuickSuggestTests.cpp tests/unit/CompletionFuzzyTests.cpp tests/unit/CompletionKindTests.cpp tests/unit/SettingsModalTests.cpp tests/unit/SettingsPanelTests.cpp tests/unit/SettingsChoiceTests.cpp
    tests/unit/GuideTests.cpp tests/unit/ShowCommandTests.cpp
    tests/unit/ExitPlanTests.cpp
    tests/unit/DisplayTests.cpp
    tests/unit/MarkdownTests.cpp
    tests/unit/LanguageTests.cpp
    tests/unit/LexerTests.cpp
    tests/unit/LexerPropertyTests.cpp
    tests/unit/PreviewTests.cpp
    tests/unit/PreviewImageTests.cpp
    tests/unit/PreviewTaskTests.cpp tests/unit/LinkCardTests.cpp tests/unit/PreviewTableScrollTests.cpp tests/unit/PreviewScrollTests.cpp
    tests/unit/PointerTests.cpp
    tests/unit/VimMouseTests.cpp
    tests/unit/PreviewFullTests.cpp
    tests/unit/StartScreenTests.cpp
    tests/unit/HtmlToMarkdownTests.cpp
    tests/unit/MarkdownPropertyTests.cpp
    tests/unit/DetectedTextPropertyTests.cpp
    tests/unit/PaletteMatchPropertyTests.cpp
    tests/unit/CommandMatchPropertyTests.cpp
    tests/unit/RichPasteTests.cpp
    tests/unit/SyntaxTests.cpp
    tests/unit/SyntaxCachePropertyTests.cpp
    tests/unit/TextBufferPropertyTests.cpp
    tests/unit/VimPatternPropertyTests.cpp
    tests/unit/JsonTests.cpp
    tests/unit/JsonPropertyTests.cpp
    tests/unit/KeyMapTests.cpp
    tests/unit/VimDeleteKeyTests.cpp
    tests/unit/LspFramesTests.cpp
    tests/unit/LspMessagesTests.cpp
    tests/unit/LspSyncPropertyTests.cpp
    tests/unit/LspFramesPropertyTests.cpp
    tests/unit/SubstitutePropertyTests.cpp
    tests/unit/LspDiagnosticsTests.cpp tests/unit/DiagnosticJumpTests.cpp tests/unit/LspReferencesTests.cpp tests/unit/LspSymbolsTests.cpp tests/unit/LspSignatureTests.cpp tests/unit/LspFormattingTests.cpp tests/unit/LspRenameTests.cpp tests/unit/LspCodeActionTests.cpp
    tests/unit/LspAnswersTests.cpp
    tests/unit/LspSnippetTests.cpp
    tests/unit/LanguageServerTests.cpp
    tests/unit/LanguageServerSlotTests.cpp
    tests/unit/LanguageServerShareTests.cpp
    tests/unit/LanguageRootTests.cpp
    tests/unit/LanguageServerCandidateTests.cpp
    tests/unit/LanguageServerLogTests.cpp
    tests/unit/TitleBarLayoutPropertyTests.cpp
    tests/unit/GridCellsPropertyTests.cpp
    tests/unit/UtfPropertyTests.cpp
    tests/unit/PrintPagesPropertyTests.cpp
    tests/unit/ShellRegistrationPropertyTests.cpp
    tests/unit/DocumentFormatTests.cpp tests/unit/EditHistoryPropertyTests.cpp)
nenenib_link(nib_tests nenenib_core)
nenenib_link(nib_tests nenenib_application)
# 版の契約（D90・#1677）は製品と同じ PROJECT_VERSION を期待値として読む（試験の翻訳単位だけ）。
set_source_files_properties(tests/unit/VersionInfoTests.cpp PROPERTIES
    COMPILE_DEFINITIONS "NIB_EXPECTED_VERSION=\"${PROJECT_VERSION}\"")
add_test(NAME nib_unit COMMAND nib_tests)
# #1324: 名指しの scope にしかない検査を門に載せる。既定実行の契約と同じ scope は飛ばす。
add_test(NAME nib_unit_scopes COMMAND nib_tests --every-scope)

# #954: Vim の差分 fuzz の再生器。eng/vim-fuzz.py が本物の Vim で測った件を fixture と同じ道で流す。
# nib_tests と同じ足場（Editing / VimTestSupport）を結ぶ設計席の道具で、CTest に登録しない。
nenenib_target(nib_vim_replay unit_tests EXECUTABLE
    tests/unit/VimReplayMain.cpp tests/unit/TestSupport.cpp tests/unit/VimTestSupport.cpp)
nenenib_link(nib_vim_replay nenenib_core)
nenenib_link(nib_vim_replay nenenib_application)

nenenib_target(nenenib_adapters adapters_win32 STATIC
    src/adapters/win32/KeyValueFields.cpp src/adapters/win32/ColorCodec.cpp
    src/adapters/win32/ThemeCodec.cpp src/adapters/win32/ThemeContrast.cpp
    src/adapters/win32/Win32ThemeAdapter.cpp
    src/adapters/win32/AbsolutePath.cpp src/adapters/win32/LocalSettingsPath.cpp
    src/adapters/win32/SettingsCodec.cpp src/adapters/win32/SettingsPaths.cpp src/adapters/win32/Win32SettingsAdapter.cpp
    src/adapters/win32/NativePath.cpp src/adapters/win32/ParentDirectory.cpp src/adapters/win32/LockFile.cpp
    src/adapters/win32/SessionCodec.cpp
    src/adapters/win32/Win32SessionAdapter.cpp src/adapters/win32/TextLines.cpp
    src/adapters/win32/BookmarkCodec.cpp src/adapters/win32/BookmarkFile.cpp
    src/adapters/win32/Win32BookmarkAdapter.cpp src/adapters/win32/Win32FolderBookmarkAdapter.cpp
    src/adapters/win32/WindowPlacementCodec.cpp src/adapters/win32/Win32WindowPlacementAdapter.cpp src/adapters/win32/Win32NibrcAdapter.cpp
    src/adapters/win32/SynchronousDocumentReader.cpp src/adapters/win32/Win32DocumentReader.cpp
    src/adapters/win32/DocumentReadShelf.cpp src/adapters/win32/DocumentChunkRead.cpp
    src/adapters/win32/HistoryCodec.cpp src/adapters/win32/Win32HistoryAdapter.cpp
    src/adapters/win32/Win32AppearanceAdapter.cpp src/adapters/win32/Win32Bell.cpp src/adapters/win32/Win32Clock.cpp src/adapters/win32/Win32UiLanguage.cpp src/adapters/win32/Win32Distribution.cpp src/adapters/win32/Win32ShellRegistration.cpp src/adapters/win32/Win32WslDistributions.cpp
    src/adapters/win32/ClipboardCalls.cpp src/adapters/win32/HtmlClipboardFormat.cpp src/adapters/win32/Win32ClipboardAdapter.cpp
    src/adapters/win32/Win32CodePageAdapter.cpp src/adapters/win32/Win32FontCollationAdapter.cpp
    src/adapters/win32/Win32FileAdapter.cpp src/adapters/win32/FileStampAt.cpp src/adapters/win32/SymbolicLinks.cpp src/adapters/win32/FileStampShelf.cpp src/adapters/win32/Win32FileStampAdapter.cpp src/adapters/win32/FileReadCalls.cpp src/adapters/win32/OutsideDocumentRead.cpp src/adapters/win32/PlacementCleanup.cpp src/adapters/win32/TemporaryFiles.cpp src/adapters/win32/ProcessInstances.cpp
    src/adapters/win32/Win32TimingAdapter.cpp src/adapters/win32/Win32MotionClock.cpp src/adapters/win32/Win32IdleWatch.cpp
    src/adapters/win32/Win32Worker.cpp src/adapters/win32/LastResortArming.cpp src/adapters/win32/FolderShelf.cpp
    src/adapters/win32/FolderListing.cpp src/adapters/win32/Win32FolderAdapter.cpp
    src/adapters/win32/ProjectSearchEntries.cpp src/adapters/win32/ProjectSearchShelf.cpp src/adapters/win32/ProjectSearchWalk.cpp src/adapters/win32/Win32ProjectSearchAdapter.cpp src/adapters/win32/PreviewShelf.cpp src/adapters/win32/PreviewRead.cpp src/adapters/win32/Win32PreviewAdapter.cpp
    src/adapters/win32/MarkdownShelf.cpp src/adapters/win32/Win32MarkdownAdapter.cpp
    src/adapters/win32/ImageShelf.cpp src/adapters/win32/ImageFileRead.cpp
    src/adapters/win32/ImageDecode.cpp src/adapters/win32/Win32ImageAdapter.cpp
    src/adapters/win32/StartListShelf.cpp src/adapters/win32/RevealShelf.cpp src/adapters/win32/RevealCall.cpp src/adapters/win32/FileEntryCalls.cpp src/adapters/win32/TrashCall.cpp src/adapters/win32/TrashProgressSink.cpp src/adapters/win32/TrashShelf.cpp src/adapters/win32/Win32FileEntryAdapter.cpp src/adapters/win32/Win32RevealAdapter.cpp src/adapters/win32/TypingWave.cpp src/adapters/win32/EmbeddedTypingSounds.cpp src/adapters/win32/TypingSoundDeck.cpp src/adapters/win32/TypingSoundShelf.cpp src/adapters/win32/Win32TypingSound.cpp src/adapters/win32/Win32StartListAdapter.cpp src/adapters/win32/SnippetShelf.cpp src/adapters/win32/SnippetFolderCalls.cpp src/adapters/win32/Win32SnippetAdapter.cpp
    src/adapters/win32/LinkOpenShelf.cpp src/adapters/win32/LinkOpenCall.cpp src/adapters/win32/Win32LinkOpenAdapter.cpp src/adapters/win32/LanguageRootShelf.cpp src/adapters/win32/Win32LanguageRootAdapter.cpp
    src/adapters/win32/AutosaveCodec.cpp src/adapters/win32/AutosaveFolder.cpp
    src/adapters/win32/AutosaveShelf.cpp
    src/adapters/win32/Win32AutosaveAdapter.cpp
    src/adapters/win32/OverlappedDrain.cpp src/adapters/win32/PipeRead.cpp src/adapters/win32/PipeWrite.cpp
    src/adapters/win32/ServerCommandLine.cpp
    src/adapters/win32/InheritedHandles.cpp src/adapters/win32/ServerChild.cpp
    src/adapters/win32/Win32LanguageServer.cpp
    src/adapters/win32/ServerSearch.cpp src/adapters/win32/ServerSearchShelf.cpp src/adapters/win32/Win32LanguageServerSearch.cpp)
nenenib_link(nenenib_adapters nenenib_core)
nenenib_link(nenenib_adapters nenenib_application)
# RegGetValueW（OS のテーマ読み取り）とエクスプローラーへの登録の Reg*（ADR 0178）。ここが advapi32 を結ぶ唯一のモジュール。
nenenib_system_link(nenenib_adapters advapi32)
# SHChangeNotify（エクスプローラーへの登録の後の知らせ・ADR 0178 の決定 1）と
# SHQueryUserNotificationState（起動画面の演出の全画面の見分け・ADR 0203 の決定 2）は shell32。
nenenib_system_link(nenenib_adapters shell32)
# クリップボード（OpenClipboard / SetClipboardData）と断りの音（MessageBeep・ADR 0153）と、起動画面の
# 演出の最後の入力とリモートの見分け（ADR 0203 の決定 1・2）は user32。
nenenib_system_link(nenenib_adapters user32)
# プレビューの画像の WIC（CoInitializeEx / CoCreateInstance・ADR 0155 の追補 59・#1412）は ole32。
# タイプライターの音の MTA の保ち（CoIncrementMTAUsage・ADR 0211）も ole32。XAudio2 は SDK の入口が
# 最初の呼び出しで xaudio2_9.dll を読み込むので、結ぶ lib は増えない。
# windowscodecs.lib は結ばない（CLSID は INITGUID で定義し、exe は windowscodecs.dll を import しない）。
nenenib_system_link(nenenib_adapters ole32)

# QLT-013: adapters/win32 のファイル読み書きは、GetTempPathW の下の試験ごとの一時フォルダ
# （tests/adapters/TemporaryTestDirectory・#1103）で往復させる（ADR 0010）。中核の分岐カバレッジ（coverage-policy.json）の対象には入れない。
nenenib_target(nib_adapter_tests adapter_tests EXECUTABLE tests/adapters/NibAdapterTests.cpp tests/adapters/SettingsVersionSixTests.cpp tests/adapters/SettingsReleasedSixTests.cpp tests/adapters/SettingsVersionSevenTests.cpp tests/adapters/SettingsReleasedSevenTests.cpp tests/adapters/SettingsVersionEightTests.cpp tests/adapters/SettingsReleasedEightTests.cpp tests/adapters/SettingsVersionNineTests.cpp tests/adapters/SettingsReleasedNineTests.cpp tests/adapters/SettingsLspCommandTests.cpp tests/adapters/IdleWatchAdapterTests.cpp tests/adapters/FileIdentityTests.cpp tests/adapters/FinalPathTests.cpp tests/adapters/SymbolicLinkSaveTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_adapter_tests nenenib_core)
nenenib_link(nib_adapter_tests nenenib_application)
nenenib_link(nib_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters COMMAND nib_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
# CI（GitHub Actions は環境変数 CI を立てる）ではシンボリックリンクを作れないことを失敗にする
# （#2329）。試験は環境変数を読まない（ARC-007）ので、構成の時に決める。
if(DEFINED ENV{CI})
    target_compile_definitions(nib_adapter_tests PRIVATE NIB_SYMBOLIC_LINKS_REQUIRED=1)
endif()

nenenib_target(nib_theme_tests adapter_tests EXECUTABLE tests/adapters/ThemeCodecTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_theme_tests nenenib_core)
nenenib_link(nib_theme_tests nenenib_application)
nenenib_link(nib_theme_tests nenenib_adapters)
add_test(NAME nib_themes COMMAND nib_theme_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

nenenib_target(nib_session_tests adapter_tests EXECUTABLE tests/adapters/SessionAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_session_tests nenenib_core)
nenenib_link(nib_session_tests nenenib_application)
nenenib_link(nib_session_tests nenenib_adapters)
add_test(NAME nib_sessions COMMAND nib_session_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

nenenib_target(nib_bookmark_tests adapter_tests EXECUTABLE tests/adapters/BookmarkAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_bookmark_tests nenenib_core)
nenenib_link(nib_bookmark_tests nenenib_application)
nenenib_link(nib_bookmark_tests nenenib_adapters)
add_test(NAME nib_bookmarks COMMAND nib_bookmark_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

nenenib_target(nib_window_placement_tests adapter_tests EXECUTABLE
    tests/adapters/WindowPlacementAdapterTests.cpp tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_window_placement_tests nenenib_core)
nenenib_link(nib_window_placement_tests nenenib_application)
nenenib_link(nib_window_placement_tests nenenib_adapters)
add_test(NAME nib_window_placements COMMAND nib_window_placement_tests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# #2373（ADR 0206 の段 2）: `.nibrc` の 2 つの置き場と読み（無い・大きい・BOM・CRLF・読めない・リンク）を
# 一時のフォルダで試す。使う人の本物の %USERPROFILE%\.nibrc には触れない。名前は nib_adapters で始め、
# `ctest -R nib_adapters` に入る。
nenenib_target(nib_nibrc_adapter_tests adapter_tests EXECUTABLE tests/adapters/NibrcAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_nibrc_adapter_tests nenenib_core)
nenenib_link(nib_nibrc_adapter_tests nenenib_application)
nenenib_link(nib_nibrc_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters_nibrc COMMAND nib_nibrc_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# #2376: 試験の置き場の道具が、前の走りの残骸（死んだ pid の `nib-tests-<pid>-<name>`）が在っても
# UBSan に落ちず、その残骸を消すことを試す。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_temporary_directory_tests adapter_tests EXECUTABLE
    tests/adapters/TemporaryTestDirectoryTests.cpp tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_temporary_directory_tests nenenib_core)
nenenib_link(nib_temporary_directory_tests nenenib_application)
nenenib_link(nib_temporary_directory_tests nenenib_adapters)
add_test(NAME nib_adapters_temporary_directory COMMAND nib_temporary_directory_tests
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

nenenib_target(nib_history_tests adapter_tests EXECUTABLE tests/adapters/HistoryAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_history_tests nenenib_core)
nenenib_link(nib_history_tests nenenib_application)
nenenib_link(nib_history_tests nenenib_adapters)
add_test(NAME nib_histories COMMAND nib_history_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})

# Issue #271: 同じフォルダの列挙とワーカー 1 本を本物のフォルダとスレッドで測る（ADR 0062）。時刻は読まず、
# 合図の受け皿だけを待つので、止まらないときはこの制限時間で落ちる。
nenenib_target(nib_folder_tests adapter_tests EXECUTABLE tests/adapters/FolderAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_folder_tests nenenib_core)
nenenib_link(nib_folder_tests nenenib_application)
nenenib_link(nib_folder_tests nenenib_adapters)
add_test(NAME nib_folders COMMAND nib_folder_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_folders PROPERTIES TIMEOUT 60)

# Issue #1442（#1018 の段 1）: 起動画面の履歴とブックマークの 1 回の読みを本物の adapter とワーカー 1 本で
# 測る（ADR 0172 の決定 3）。時刻は読まず、合図の受け皿だけを待つので、止まらないときはこの制限時間で
# 落ちる。
nenenib_target(nib_start_list_tests adapter_tests EXECUTABLE tests/adapters/StartListAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_start_list_tests nenenib_core)
nenenib_link(nib_start_list_tests nenenib_application)
nenenib_link(nib_start_list_tests nenenib_adapters)
add_test(NAME nib_start_lists COMMAND nib_start_list_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_start_lists PROPERTIES TIMEOUT 60)

# Issue #1945（LSP 段 S4）: 言語サーバーの探し（Win32LanguageServerSearch）を、作った一時のフォルダを置き場に
# して本物のワーカー 1 本で測る（本物の PATH に依らない）。時刻は読まず、合図の受け皿だけを待つので、止まらない
# ときはこの制限時間で落ちる。`--system` はこの機械の置き場で探して見つかった物を出す道具（CTest に載せない）。
nenenib_target(nib_server_search_tests adapter_tests EXECUTABLE tests/adapters/ServerSearchAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_server_search_tests nenenib_core)
nenenib_link(nib_server_search_tests nenenib_application)
nenenib_link(nib_server_search_tests nenenib_adapters)
add_test(NAME nib_server_searches COMMAND nib_server_search_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_server_searches PROPERTIES TIMEOUT 60)

# Issue #515: 自動退避の置き場を本物のフォルダとワーカー 1 本で測る（ADR 0137 の決定 8）。時刻は読まず、
# 合図の受け皿だけを待つので、止まらないときはこの制限時間で落ちる。
nenenib_target(nib_autosave_tests adapter_tests EXECUTABLE tests/adapters/AutosaveAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_autosave_tests nenenib_core)
nenenib_link(nib_autosave_tests nenenib_application)
nenenib_link(nib_autosave_tests nenenib_adapters)
add_test(NAME nib_autosave COMMAND nib_autosave_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_autosave PROPERTIES TIMEOUT 60)

# ADR 0204 の段 B1（#1014）: エクスプローラーからファイルとフォルダを作る・名前を変える Win32 の呼び出しを
# 本物のフォルダで試す。ごみ箱へ送る道は呼ばない（本物のごみ箱を汚さない）。名前は nib_adapters で始め、
# `ctest -R nib_adapters` に入る。
nenenib_target(nib_file_entry_tests adapter_tests EXECUTABLE tests/adapters/FileEntryAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_file_entry_tests nenenib_core)
nenenib_link(nib_file_entry_tests nenenib_application)
nenenib_link(nib_file_entry_tests nenenib_adapters)
add_test(NAME nib_adapters_file_entries COMMAND nib_file_entry_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_file_entries PROPERTIES TIMEOUT 60)

# ADR 0205（#2264）: 自分で登録するスニペットのフォルダの読みを本物のフォルダで試す（無いフォルダ・
# MAX_PATH を越える経路・読めないファイル・大きすぎるファイル）。エクスプローラーで開く道は呼ばない。
# 名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_snippet_adapter_tests adapter_tests EXECUTABLE tests/adapters/SnippetAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_snippet_adapter_tests nenenib_core)
nenenib_link(nib_snippet_adapter_tests nenenib_application)
nenenib_link(nib_snippet_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters_snippets COMMAND nib_snippet_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_snippets PROPERTIES TIMEOUT 60)

# Issue #2514: 裏の仕事の結果を置く棚が、合図を結ぶ前に届いた結果を結んだときに 1 回知らせることを棚ごとに
# 試す。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_shelf_bind_tests adapter_tests EXECUTABLE tests/adapters/ShelfBindTests.cpp)
nenenib_link(nib_shelf_bind_tests nenenib_core)
nenenib_link(nib_shelf_bind_tests nenenib_application)
nenenib_link(nib_shelf_bind_tests nenenib_adapters)
add_test(NAME nib_adapters_shelf_bind COMMAND nib_shelf_bind_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_shelf_bind PROPERTIES TIMEOUT 60)

# 製品と試験の exe に埋める音（#2515・ADR 0211）。rc の依存の走査は RCDATA のファイルを拾わないので、
# 差し替えたら rc を作り直すよう名指しする。ファイルの過不足とバイト列は CNF-018 が見る。
file(GLOB NENENIB_TYPING_SOUNDS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/adapters/win32/sounds/*.wav")
list(APPEND NENENIB_TYPING_SOUNDS "${CMAKE_SOURCE_DIR}/src/adapters/win32/TypingSounds.rc")

# ADR 0211（#2505）: タイプライターの音の XAudio2 の adapter。波の読みと voice の割り当ては純関数で、実物は
# 全部 0 の波形だけを流す（耳に聞こえない）。exe に埋めた本物の音は、バイト列を読むだけで鳴らさない。音の機器の
# 無い機械では no_device を合格にする。待つのは合図のセマフォだけなので TIMEOUT を付ける。
nenenib_target(nib_typing_sound_tests adapter_tests EXECUTABLE tests/adapters/TypingSoundAdapterTests.cpp
    tests/adapters/TypingSoundAdapterTests.rc)
set_source_files_properties(tests/adapters/TypingSoundAdapterTests.rc PROPERTIES OBJECT_DEPENDS "${NENENIB_TYPING_SOUNDS}")
nenenib_link(nib_typing_sound_tests nenenib_core)
nenenib_link(nib_typing_sound_tests nenenib_application)
nenenib_link(nib_typing_sound_tests nenenib_adapters)
add_test(NAME nib_adapters_typing_sound COMMAND nib_typing_sound_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_typing_sound PROPERTIES TIMEOUT 60)

# Issue #498: MAX_PATH を超える経路の書く・読む・置き換え・列挙・消すを本物のフォルダで測る。
# 名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。列挙はワーカー 1 本の合図だけを待つ。
nenenib_target(nib_long_path_tests adapter_tests EXECUTABLE tests/adapters/LongPathAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_long_path_tests nenenib_core)
nenenib_link(nib_long_path_tests nenenib_application)
nenenib_link(nib_long_path_tests nenenib_adapters)
add_test(NAME nib_adapters_long_paths COMMAND nib_long_path_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_long_paths PROPERTIES TIMEOUT 60)

# Issue #1412（親 #1381）: プレビューの画像の読み（Win32ImageAdapter）を本物のファイル・ワーカー 1 本・WIC
# で測る（ADR 0155 の追補 54）。時刻は読まず、合図の受け皿だけを待つので、止まらないときはこの制限時間で
# 落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_image_adapter_tests adapter_tests EXECUTABLE tests/adapters/ImageAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_image_adapter_tests nenenib_core)
nenenib_link(nib_image_adapter_tests nenenib_application)
nenenib_link(nib_image_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters_images COMMAND nib_image_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_images PROPERTIES TIMEOUT 60)

# #1003 段 G3: プロジェクトの全文検索の adapter（Win32ProjectSearchAdapter）を本物のフォルダ・ファイル・
# ワーカー 1 本で測る（ADR 0167 の決定 7）。16 MiB を超える見本を書く。時刻は読まず、合図の受け皿だけを
# 待つので、止まらないときはこの制限時間で落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_project_search_adapter_tests adapter_tests EXECUTABLE tests/adapters/ProjectSearchAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_project_search_adapter_tests nenenib_core)
nenenib_link(nib_project_search_adapter_tests nenenib_application)
nenenib_link(nib_project_search_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters_project_search COMMAND nib_project_search_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_project_search PROPERTIES TIMEOUT 120)

# Issue #1793: プレビューの窓の読み（Win32PreviewAdapter・ADR 0189 の決定 4・8）を本物のファイルと
# ワーカー 1 本で測る。16 MiB を超える見本を書く。時刻は読まず、合図の受け皿だけを待つので、止まらない
# ときはこの制限時間で落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_preview_adapter_tests adapter_tests EXECUTABLE tests/adapters/PreviewAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_preview_adapter_tests nenenib_core)
nenenib_link(nib_preview_adapter_tests nenenib_application)
nenenib_link(nib_preview_adapter_tests nenenib_adapters)
add_test(NAME nib_adapters_preview COMMAND nib_preview_adapter_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_preview PROPERTIES TIMEOUT 120)

# Issue #993: 開く道の読み（Win32DocumentReader）を本物のファイルとワーカー 1 本で測る（ADR 0159）。
# 65 MiB の見本を書いて塊の仕事で読む。時刻は読まず、合図の受け皿だけを待つので、止まらないときは
# この制限時間で落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_document_reader_tests adapter_tests EXECUTABLE tests/adapters/DocumentReaderTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_document_reader_tests nenenib_core)
nenenib_link(nib_document_reader_tests nenenib_application)
nenenib_link(nib_document_reader_tests nenenib_adapters)
add_test(NAME nib_adapters_document_reader COMMAND nib_document_reader_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_document_reader PROPERTIES TIMEOUT 120)

# Issue #1940: 言語サーバーの root を印で探す本物（Win32LanguageRootAdapter・ADR 0161 の 2026-11-22 の
# 追補）を、一時フォルダの本物の印とワーカー 1 本で測る。待つのは合図の受け皿だけなので、止まらない
# ときはこの制限時間で落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_language_root_tests adapter_tests EXECUTABLE tests/adapters/LanguageRootAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_language_root_tests nenenib_core)
nenenib_link(nib_language_root_tests nenenib_application)
nenenib_link(nib_language_root_tests nenenib_adapters)
add_test(NAME nib_adapters_language_root COMMAND nib_language_root_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_language_root PROPERTIES TIMEOUT 60)

# Issue #2327: 開いているファイルの印を裏で読む本物（Win32FileStampAdapter・ADR 0202 の段 2）を、
# 一時フォルダの本物のファイルとワーカー 1 本で測る。待つのは合図の受け皿だけなので、止まらない
# ときはこの制限時間で落ちる。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_file_stamp_tests adapter_tests EXECUTABLE tests/adapters/FileStampAdapterTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_file_stamp_tests nenenib_core)
nenenib_link(nib_file_stamp_tests nenenib_application)
nenenib_link(nib_file_stamp_tests nenenib_adapters)
add_test(NAME nib_adapters_file_stamp COMMAND nib_file_stamp_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_file_stamp PROPERTIES TIMEOUT 60)

# Issue #1290: 開く道の塊の読みを、塊の境がどこに来ても一括の読みと同じかで見る性質の試験（ADR 0159）。
# 本物のファイルとワーカー 1 本。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_document_chunk_property_tests adapter_tests EXECUTABLE tests/adapters/DocumentChunkPropertyTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_document_chunk_property_tests nenenib_core)
nenenib_link(nib_document_chunk_property_tests nenenib_application)
nenenib_link(nib_document_chunk_property_tests nenenib_adapters)
add_test(NAME nib_adapters_document_chunk_property COMMAND nib_document_chunk_property_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_document_chunk_property PROPERTIES TIMEOUT 60)

# Issue #1290: 自動退避の一覧と本文の 2 ファイルの組に傷を入れ、残骸・読み・forget を模型と照らす
# 性質の試験（ADR 0137）。本物のフォルダ。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_autosave_pair_property_tests adapter_tests EXECUTABLE tests/adapters/AutosavePairPropertyTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_autosave_pair_property_tests nenenib_core)
nenenib_link(nib_autosave_pair_property_tests nenenib_application)
nenenib_link(nib_autosave_pair_property_tests nenenib_adapters)
add_test(NAME nib_adapters_autosave_pair_property COMMAND nib_autosave_pair_property_tests WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_autosave_pair_property PROPERTIES TIMEOUT 120)

# Issue #897: 設定・前回のタブ・履歴・ブックマーク・自動退避の台帳の復号に、固定 seed で壊した
# バイト列を通す性質の試験。ファイルには触れない。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_persisted_property_tests adapter_tests EXECUTABLE tests/adapters/PersistedFormatPropertyTests.cpp)
nenenib_link(nib_persisted_property_tests nenenib_core)
nenenib_link(nib_persisted_property_tests nenenib_application)
nenenib_link(nib_persisted_property_tests nenenib_adapters)
add_test(NAME nib_adapters_persisted_property COMMAND nib_persisted_property_tests --persisted-property WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_persisted_property PROPERTIES TIMEOUT 60)
nenenib_target(nib_cfhtml_property_tests adapter_tests EXECUTABLE tests/adapters/HtmlClipboardFormatPropertyTests.cpp)
nenenib_link(nib_cfhtml_property_tests nenenib_core)
nenenib_link(nib_cfhtml_property_tests nenenib_application)
nenenib_link(nib_cfhtml_property_tests nenenib_adapters)
add_test(NAME nib_adapters_cfhtml_property COMMAND nib_cfhtml_property_tests --cfhtml-property WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_cfhtml_property PROPERTIES TIMEOUT 60)

# Issue #1020（親 #994）: 言語サーバーの adapter を本物の子プロセス・名前つきパイプ・Job Object で通す
# （ADR 0160 の決定 9・ADR 0126）。替え玉のサーバー nib_fake_language_server は CTest に登録せず、試験の exe が
# 第 1 引数の経路から起こす。時刻は読まず handle の立ちだけを待つので、止まらないときはこの制限時間で落ちる。
nenenib_target(nib_fake_language_server adapter_tests EXECUTABLE tests/adapters/FakeLanguageServerMain.cpp)
nenenib_target(nib_language_server_tests adapter_tests EXECUTABLE tests/adapters/LanguageServerTests.cpp)
nenenib_link(nib_language_server_tests nenenib_core)
nenenib_link(nib_language_server_tests nenenib_application)
nenenib_link(nib_language_server_tests nenenib_adapters)
add_dependencies(nib_language_server_tests nib_fake_language_server)
add_test(NAME nib_language_server COMMAND nib_language_server_tests $<TARGET_FILE:nib_fake_language_server>
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_language_server PROPERTIES TIMEOUT 60)

# Issue #1625: 最後の砦（ADR 0137 の追補）を本当に std::terminate を起こす子 process で通す。子
# nib_last_resort_child は CTest に登録せず、試験の exe が第 1 引数の経路から起こす。子の終わりは上限つきで
# 待つ（固まれば子を殺して落とす）。名前は nib_adapters で始め、`ctest -R nib_adapters` に入る。
nenenib_target(nib_last_resort_child adapter_tests EXECUTABLE tests/adapters/LastResortChildMain.cpp)
nenenib_link(nib_last_resort_child nenenib_core)
nenenib_link(nib_last_resort_child nenenib_application)
nenenib_link(nib_last_resort_child nenenib_adapters)
nenenib_target(nib_last_resort_tests adapter_tests EXECUTABLE tests/adapters/LastResortTests.cpp
    tests/adapters/TemporaryTestDirectory.cpp)
nenenib_link(nib_last_resort_tests nenenib_core)
nenenib_link(nib_last_resort_tests nenenib_application)
nenenib_link(nib_last_resort_tests nenenib_adapters)
add_dependencies(nib_last_resort_tests nib_last_resort_child)
add_test(NAME nib_adapters_last_resort COMMAND nib_last_resort_tests $<TARGET_FILE:nib_last_resort_child>
         WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
set_tests_properties(nib_adapters_last_resort PROPERTIES TIMEOUT 180)

nenenib_target(nenenib_window ui_win32 STATIC
    src/ui/win32/CoverWindow.cpp src/ui/win32/DeviceWarmup.cpp src/ui/win32/Direct2DRenderer.cpp src/ui/win32/Direct2DRendererContextMenu.cpp src/ui/win32/Direct2DRendererSettings.cpp src/ui/win32/Direct2DRendererCaretMotion.cpp src/ui/win32/Direct2DRendererBackdrop.cpp src/ui/win32/Direct2DRendererZen.cpp src/ui/win32/Direct2DRendererGutter.cpp src/ui/win32/FrameBackdrop.cpp src/ui/win32/EditorWindowIdlePlay.cpp src/ui/win32/IdlePlayPainter.cpp src/ui/win32/PaneEmphasisPainter.cpp src/ui/win32/Direct2DRendererPanes.cpp src/ui/win32/Direct2DRendererStatusAfter.cpp src/ui/win32/Direct2DRendererDecorations.cpp src/ui/win32/CaretMotionFollower.cpp src/ui/win32/CaretSparksFollower.cpp src/ui/win32/Direct2DRendererCompletion.cpp src/ui/win32/Direct2DRendererPreview.cpp src/ui/win32/Direct2DRendererTitleBar.cpp src/ui/win32/Direct2DRendererDetail.cpp src/ui/win32/Direct2DRendererMotionLabels.cpp src/ui/win32/MotionLabelBox.cpp src/ui/win32/TabTipLayout.cpp src/ui/win32/HoverTipLayout.cpp src/ui/win32/LinkCardFormats.cpp src/ui/win32/PanelTextFormats.cpp src/ui/win32/LinkCardLayout.cpp src/ui/win32/Direct2DRendererLinkCard.cpp src/ui/win32/InputLinePromptText.cpp src/ui/win32/EditorWindow.cpp src/ui/win32/EditorWindowDetail.cpp src/ui/win32/EditorWindowLifecycle.cpp src/ui/win32/EditorWindowPointer.cpp src/ui/win32/EditorWindowCaretMotion.cpp src/ui/win32/EditorWindowKeys.cpp
    src/ui/win32/EditorWindowOperations.cpp src/ui/win32/EditorWindowContextMenu.cpp src/ui/win32/EditorWindowSettings.cpp src/ui/win32/EditorWindowVimKeys.cpp src/ui/win32/SettingsInput.cpp src/ui/win32/VimKeysInput.cpp src/ui/win32/EditorWindowCompletion.cpp src/ui/win32/EditorWindowLinkCard.cpp src/ui/win32/EditorWindowTableScroll.cpp src/ui/win32/EditorWindowIme.cpp src/ui/win32/EditorWindowExplorer.cpp src/ui/win32/EditorWindowSplit.cpp src/ui/win32/EditorWindowTabDrag.cpp src/ui/win32/EditorPointer.cpp src/ui/win32/FileDialog.cpp src/ui/win32/FileDrop.cpp
    src/ui/win32/FileFailureText.cpp src/ui/win32/FullscreenWindow.cpp
    src/ui/win32/FontFallbackCache.cpp src/ui/win32/FallbackSegmentMemo.cpp src/ui/win32/FontFallbackKey.cpp src/ui/win32/FallbackRunSource.cpp src/ui/win32/PrimaryFontCoverage.cpp src/ui/win32/ScriptRunSink.cpp
    src/ui/win32/BodyGlyphCollector.cpp src/ui/win32/ReplacedTints.cpp src/ui/win32/InvisibleMarkBoxes.cpp src/ui/win32/InvisibleMarkUnits.cpp src/ui/win32/BodyTextLayouts.cpp src/ui/win32/SystemFontFamilies.cpp src/ui/win32/Win32Printer.cpp src/ui/win32/PrintComposition.cpp src/ui/win32/PrintDialog.cpp src/ui/win32/PrintPageDrawing.cpp src/ui/win32/PrintPaperSizes.cpp src/ui/win32/PrintRendering.cpp src/ui/win32/TextLayoutPoint.cpp src/ui/win32/GutterTextLayouts.cpp src/ui/win32/PaletteRowLayouts.cpp src/ui/win32/ExplorerPainter.cpp src/ui/win32/KeycapPainter.cpp src/ui/win32/StartScreenPainter.cpp src/ui/win32/ContextMenuPainter.cpp src/ui/win32/SettingsPanelPainter.cpp src/ui/win32/SettingsPlacement.cpp src/ui/win32/VimKeysPainter.cpp src/ui/win32/Direct2DRendererVimKeys.cpp src/ui/win32/SettingsPanelFormats.cpp src/ui/win32/CompletionPainter.cpp src/ui/win32/CompletionLayouts.cpp src/ui/win32/ExplorerShapes.cpp src/ui/win32/LineUtf16Evaluation.cpp src/ui/win32/PresentedMilestones.cpp src/ui/win32/StatusLayoutDemand.cpp src/ui/win32/GuideKeyWidth.cpp src/ui/win32/WindowLines.cpp src/ui/win32/WindowCorners.cpp src/ui/win32/WindowPlacementCalls.cpp src/ui/win32/WindowBackdrop.cpp
    src/ui/win32/PreviewTextLayouts.cpp src/ui/win32/PreviewBlockTops.cpp src/ui/win32/PreviewScrollFold.cpp src/ui/win32/PreviewBrushes.cpp src/ui/win32/PreviewMetrics.cpp src/ui/win32/PreviewTableMetrics.cpp
    src/ui/win32/PreviewPane.cpp src/ui/win32/MinimapPicture.cpp src/ui/win32/FullPreviewBody.cpp src/ui/win32/ZenColumn.cpp src/ui/win32/SaveQuestion.cpp src/ui/win32/AskDisplayForm.cpp src/ui/win32/DisplayQuestionBox.cpp src/ui/win32/ClosingConfirm.cpp
    src/ui/win32/PreviewInlineImages.cpp src/ui/win32/PreviewImageObject.cpp src/ui/win32/PreviewBitmaps.cpp
    src/ui/win32/ProjectHitPainter.cpp src/ui/win32/PreviewPanePainter.cpp)
nenenib_link(nenenib_window nenenib_core)
nenenib_link(nenenib_window nenenib_application)
# ole32: IFileOpenDialog / IFileSaveDialog（ADR 0010 の決定 10）。ダイアログは窓の一部である。
# imm32: IMM32 の変換文字列と候補窓（ADR 0014 の決定 1）。IME は窓への入力なので ui/win32 に置く。
# shell32: WM_DROPFILES の名前と転送メモリだけを扱う（ADR 0116）と、フォルダ選びの箱の場所の
# SHCreateItemFromParsingName（ADR 0162 の追補 #1450）。
# comdlg32: 印刷のダイアログ PrintDlgExW、prntvpt: その DEVMODE を print ticket に写す（ADR 0177 の決定 6）。
# comctl32: 「保存しますか」の TaskDialogIndirect（v6・ADR 0133 の追補 #1282）。
# shcore: 画面ごとの DPI の GetDpiForMonitor（窓の位置と大きさの判定・ADR 0199 の決定 5）。
foreach(library IN ITEMS user32 d2d1 dwrite dxgi d3d11 dcomp dwmapi imm32 ole32 shell32 comdlg32 prntvpt comctl32 shcore)
    nenenib_system_link(nenenib_window ${library})
endforeach()

# Issue #300: ui/win32 の描画の保持（字体選択 ADR 0071・字形 ADR 0073）の契約を窓を作らずに確かめる
# （ADR 0077）。OS 資源は DirectWrite / WIC とメモリ上の DROPFILES（ADR 0116）。
nenenib_target(nib_window_tests window_tests EXECUTABLE
    tests/ui/NibWindowTests.cpp tests/ui/WindowChecks.cpp tests/ui/DirectWriteFactory.cpp
    tests/ui/ScriptedTextSource.cpp tests/ui/ScriptedFontFallback.cpp tests/ui/SoftwareTarget.cpp
    tests/ui/FallbackKeyTests.cpp tests/ui/FallbackCacheTests.cpp tests/ui/FileDropTests.cpp
    tests/ui/GutterLayoutTests.cpp tests/ui/DeviceWarmupTests.cpp tests/ui/WindowTimerTests.cpp
    tests/ui/WheelTurnTests.cpp
    tests/ui/GlyphCollectorTests.cpp tests/ui/GlyphPixelTests.cpp tests/ui/BodyTextLayoutTests.cpp
    tests/ui/GridRenderTests.cpp tests/ui/PresentedMilestoneTests.cpp
    tests/ui/ReplacedTintTests.cpp tests/ui/FallbackRangeTests.cpp tests/ui/PreviewLayoutTests.cpp tests/ui/PreviewScrollFoldTests.cpp
    tests/ui/FallbackSegmentMemoTests.cpp
    tests/ui/ForwardingFont.cpp
    tests/ui/StatusDemandTests.cpp tests/ui/SyntaxRenderTests.cpp tests/ui/DiagnosticWaveTests.cpp
    tests/ui/PaletteLayoutTests.cpp tests/ui/ExplorerPaintTests.cpp tests/ui/PointerPressTests.cpp tests/ui/GuideKeyWidthTests.cpp
    tests/ui/CaptionPressTests.cpp tests/ui/WindowHitTests.cpp
    tests/ui/PrintRenderTests.cpp tests/ui/MemoryXpsTarget.cpp tests/ui/MemoryPackageTarget.cpp
    tests/ui/MatchParenOutlineTests.cpp tests/ui/CaretMotionPaintTests.cpp tests/ui/CaretSparksPaintTests.cpp tests/ui/IdlePlayPaintTests.cpp tests/ui/IdlePlayBackdropTests.cpp tests/ui/IndentGuidePaintTests.cpp tests/ui/InvisibleMarkPaintTests.cpp tests/ui/BracketColorPaintTests.cpp tests/ui/GhostTextPaintTests.cpp tests/ui/MotionLabelPaintTests.cpp tests/ui/TabTipPaintTests.cpp tests/ui/TabDiskPaintTests.cpp tests/ui/HoverTipPaintTests.cpp tests/ui/LinkCardPaintTests.cpp tests/ui/SaveQuestionTests.cpp tests/ui/DisplayQuestionTests.cpp tests/ui/ClosingConfirmTests.cpp tests/ui/SubstituteConfirmPaintTests.cpp
    tests/ui/VimSpecialKeyTests.cpp tests/ui/ClosingStepsTests.cpp tests/ui/OpeningStepsTests.cpp tests/ui/TypingSoundWiringTests.cpp
    tests/ui/PreviewCycleKeyTests.cpp tests/ui/MinimapPaintTests.cpp tests/ui/MinimapPressTests.cpp
    tests/ui/StandardKeyTests.cpp
    tests/ui/WordDeletionKeyTests.cpp tests/ui/PreviewImagePaintTests.cpp
    tests/ui/StartScreenPaintTests.cpp tests/ui/WindowCornerTests.cpp tests/ui/WindowBackdropTests.cpp
    tests/ui/LanguageTextTests.cpp tests/ui/ProjectHitPaintTests.cpp
    tests/ui/ContextMenuPaintTests.cpp tests/ui/FinderPreviewPaintTests.cpp
    tests/ui/CompletionPaintTests.cpp
    tests/ui/SettingsPanelPaintTests.cpp tests/ui/SettingsInputTests.cpp tests/ui/VimKeysQuestionTests.cpp tests/ui/DeliveryStepsTests.cpp
    tests/ui/SplitPressTests.cpp tests/ui/TabDragPressTests.cpp tests/ui/TextDragPointerTests.cpp tests/ui/PaneEmphasisPaintTests.cpp
    tests/ui/FullscreenWindowTests.cpp tests/ui/TextFormatHandTests.cpp
    tests/ui/PanelFormatTests.cpp)
nenenib_link(nib_window_tests nenenib_core)
nenenib_link(nib_window_tests nenenib_application)
nenenib_link(nib_window_tests nenenib_window)
foreach(library IN ITEMS ole32 d2d1 dwrite windowscodecs)
    nenenib_system_link(nib_window_tests ${library})
endforeach()
add_test(NAME nib_window COMMAND nib_window_tests)

# #2505: 本窓 EditorWindow が打鍵の音の 2 つの関数（sound_after_frame・hold_pressed_key）を呼ぶ事を、
# 使う人の画面に出ない別の desktop に作った本窓で確かめる（ADR 0211）。替え玉のポートは tests/unit の
# inline の足場を借りるので、nib_scroll_probe と同じ土台（preview_tests）に置く。
nenenib_target(nib_window_sound_tests preview_tests EXECUTABLE tests/preview/WindowSoundTests.cpp)
nenenib_link(nib_window_sound_tests nenenib_core)
nenenib_link(nib_window_sound_tests nenenib_application)
nenenib_link(nib_window_sound_tests nenenib_adapters)
nenenib_link(nib_window_sound_tests nenenib_window)
foreach(library IN ITEMS ole32 d2d1 dwrite)
    nenenib_system_link(nib_window_sound_tests ${library})
endforeach()
target_include_directories(nib_window_sound_tests PRIVATE "${CMAKE_SOURCE_DIR}/tests/unit")
# 本窓は comctl32 の v6（manifest の依存）の箱を結ぶ。この試験は箱を出さず manifest も持たないので、
# 製品と同じ遅延読み込みにして起動で引かない。
target_link_options(nib_window_sound_tests PRIVATE /DELAYLOAD:comctl32.dll)
target_link_libraries(nib_window_sound_tests PRIVATE delayimp)
add_test(NAME nib_window_sound COMMAND nib_window_sound_tests)
# 問いの箱が出ると、見えない desktop の上で答えを待ち続けるので、止まりは TIMEOUT で落とす。
# 本窓を描けない環境では 77 を返し、合格ではなく Skipped と見せる（WindowSoundTests.cpp の not_measured）。
set_tests_properties(nib_window_sound PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)

# ADR 0151 の決定 18（#784）: Markdown プレビューを offscreen（WIC の bitmap）に描いて PNG に落とす
# 確かめの道具。製品の旗は足さず、CTest に登録しない（設計席が PNG を Read で見る）。
nenenib_target(nib_preview_capture preview_tests EXECUTABLE tests/preview/PreviewCapture.cpp)
nenenib_link(nib_preview_capture nenenib_core)
nenenib_link(nib_preview_capture nenenib_application)
nenenib_link(nib_preview_capture nenenib_window)
nenenib_link(nib_preview_capture nenenib_adapters)
foreach(library IN ITEMS ole32 d2d1 dwrite windowscodecs)
    nenenib_system_link(nib_preview_capture ${library})
endforeach()

# #1836: 設定の面（右の引き出し）を offscreen に描いて PNG に落とす確かめの道具（nib_preview_capture と
# 同じ土台・製品の旗は足さず、CTest に登録しない）。
nenenib_target(nib_settings_capture preview_tests EXECUTABLE tests/preview/SettingsCapture.cpp)
nenenib_link(nib_settings_capture nenenib_core)
nenenib_link(nib_settings_capture nenenib_application)
nenenib_link(nib_settings_capture nenenib_window)
foreach(library IN ITEMS ole32 d2d1 dwrite windowscodecs)
    nenenib_system_link(nib_settings_capture ${library})
endforeach()

nenenib_target(NeNeNib app EXECUTABLE src/app/Main.cpp src/app/NeNeNib.rc)
# rc の ICON が指す生成物（eng/render-app-icon.py・#1580・ADR 0185）。rc の依存の走査は ICON の
# ファイルを拾わないので、差し替えたら rc を作り直すよう名指しする。
set_source_files_properties(src/app/NeNeNib.rc PROPERTIES OBJECT_DEPENDS
    "${CMAKE_SOURCE_DIR}/src/app/NeNeNib.ico;${CMAKE_SOURCE_DIR}/src/ui/win32/AppIconResource.hpp;${NENENIB_TYPING_SOUNDS}")
set_source_files_properties("${NENENIB_MANIFEST}" PROPERTIES GENERATED TRUE)
target_sources(NeNeNib PRIVATE "${NENENIB_MANIFEST}")
target_include_directories(NeNeNib PRIVATE "${NENENIB_GENERATED_DIR}")
nenenib_link(NeNeNib nenenib_core)
nenenib_link(NeNeNib nenenib_application)
nenenib_link(NeNeNib nenenib_adapters)
nenenib_link(NeNeNib nenenib_window)
nenenib_system_link(NeNeNib user32)
# ole32: CoInitializeEx（合成ルートで 1 回）。shell32: CommandLineToArgvW（ADR 0010 の決定 10・11）。
nenenib_system_link(NeNeNib ole32)
nenenib_system_link(NeNeNib shell32)
set_property(TARGET NeNeNib PROPERTY WIN32_EXECUTABLE TRUE)
# ADR 0130: 窓を見せた後にしか要らない描画と文字組みの DLL は遅延読み込みにする（製品の target だけ）。
# ADR 0177 の決定 6: 印刷のダイアログと print ticket の DLL も、最初の印刷のときだけ読む。
# ADR 0133 の追補（#1282）: 「保存しますか」の comctl32（v6 は manifest の依存）も、最初の箱のときだけ読む。
target_link_options(NeNeNib PRIVATE /DELAYLOAD:d3d11.dll /DELAYLOAD:d2d1.dll /DELAYLOAD:dcomp.dll
    /DELAYLOAD:dxgi.dll /DELAYLOAD:DWrite.dll /DELAYLOAD:comdlg32.dll /DELAYLOAD:prntvpt.dll
    /DELAYLOAD:comctl32.dll)
target_link_libraries(NeNeNib PRIVATE delayimp)

# ADR 0082: 開発用の閉じた比較。unit は inline の足場だけ借用する。CTest に載せるのは期待の
# 照合だけ（nib_probe_expectations・#1604・時間は測らない）。
nenenib_target(nib_perf_probes performance_tests EXECUTABLE
    tests/performance/ProbeMain.cpp tests/performance/ProbeWorkload.cpp
    tests/performance/ScopedProbe.cpp tests/performance/BufferProbe.cpp
    tests/performance/PaletteProbe.cpp tests/performance/ConversionProbe.cpp
    tests/performance/SearchProbe.cpp tests/performance/PatternProbe.cpp
    tests/performance/FrameProbe.cpp tests/performance/FrameRowsProbe.cpp
    tests/performance/SearchSnapshotProbe.cpp
    tests/performance/PreviewCaretProbe.cpp tests/performance/FrameDocumentProbe.cpp
    tests/performance/StatusItemsProbe.cpp
    tests/performance/FileNameProbe.cpp tests/performance/TabDisplayProbe.cpp
    tests/performance/CommandInputProbe.cpp tests/performance/CommandInputControllerProbe.cpp
    tests/performance/ExCompletionProbe.cpp tests/performance/ExCompletionFrameProbe.cpp
    tests/performance/CompletionPrefixProbe.cpp
    tests/performance/PaletteChoiceProbe.cpp
    tests/performance/OperationChoiceProbe.cpp
    tests/performance/SearchSpanProbe.cpp tests/performance/TextObjectProbe.cpp
    tests/performance/MarkdownProbe.cpp tests/performance/NewlineIndexProbe.cpp
    tests/performance/CountedHeap.cpp tests/performance/LexerProbe.cpp
    tests/performance/ExplorerFrameProbe.cpp tests/performance/VimBlockProbe.cpp
    tests/performance/WordObjectProbe.cpp
    tests/performance/VimFollowProbe.cpp tests/performance/EditedHistoryProbe.cpp
    tests/performance/PieceListProbe.cpp
    tests/performance/SubstituteProbe.cpp tests/performance/ExLinesProbe.cpp tests/performance/PatternCostProbe.cpp
    tests/performance/PatternProgramProbe.cpp
    tests/performance/SearchObjectProbe.cpp tests/performance/WordTableProbe.cpp
    tests/performance/KeystrokeCostProbe.cpp)
nenenib_link(nib_perf_probes nenenib_core)
nenenib_link(nib_perf_probes nenenib_application)
nenenib_link(nib_perf_probes nenenib_adapters)
target_include_directories(nib_perf_probes PRIVATE "${CMAKE_SOURCE_DIR}/tests/unit")
execute_process(COMMAND git -C "${CMAKE_SOURCE_DIR}" rev-parse HEAD
    OUTPUT_VARIABLE NIB_PROBE_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND git -C "${CMAKE_SOURCE_DIR}" status --porcelain --untracked-files=no
    OUTPUT_VARIABLE NIB_PROBE_DIRTY OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
file(SHA256 "${CMAKE_SOURCE_DIR}/eng/tool-versions.json" NIB_PROBE_TOOLCHAIN_HASH)
target_compile_definitions(nib_perf_probes PRIVATE
    NIB_PROBE_COMMIT="${NIB_PROBE_COMMIT}" NIB_PROBE_DIRTY="$<BOOL:${NIB_PROBE_DIRTY}>"
    NIB_PROBE_COMPILER="${CMAKE_CXX_COMPILER_VERSION}" NIB_PROBE_CONFIGURATION="$<CONFIG>"
    NIB_PROBE_TOOLCHAIN_HASH="${NIB_PROBE_TOOLCHAIN_HASH}")
# #1604: 全 workload の warmup の結果が表の期待と合うか（重い workload は ProbeMain.cpp の表で
# 名指しで外す・外した分は eng/probe-smoke.ps1）。節目を書かず、時間は判定しない。
# #2284: Debug で 1 本 60 秒に収めるため、流す workload を位置の交互で 2 組に分ける（和の確認は
# ProbeMain.cpp の `parts_cover_once`・組の数を変えるときは 2 本とも直す）。
add_test(NAME nib_probe_expectations_1 COMMAND nib_perf_probes --expectations 1/2)
add_test(NAME nib_probe_expectations_2 COMMAND nib_perf_probes --expectations 2/2)
set_tests_properties(nib_probe_expectations_1 nib_probe_expectations_2 PROPERTIES TIMEOUT 60)

# #818: Markdown プレビューの差し替えの費用の probe（ADR 0155 の決定 7）。nib_preview_capture と同じ
# 土台で、時刻は adapters の Win32TimingAdapter の節目だけで取る（ARC-007）。CTest に登録しない。
nenenib_target(nib_preview_probe preview_tests EXECUTABLE
    tests/preview/PreviewProbe.cpp tests/preview/Sha256.cpp)
nenenib_link(nib_preview_probe nenenib_core)
nenenib_link(nib_preview_probe nenenib_application)
nenenib_link(nib_preview_probe nenenib_adapters)
nenenib_link(nib_preview_probe nenenib_window)
foreach(library IN ITEMS ole32 d2d1 dwrite windowscodecs)
    nenenib_system_link(nib_preview_probe ${library})
endforeach()
target_compile_definitions(nib_preview_probe PRIVATE
    NIB_PROBE_COMMIT="${NIB_PROBE_COMMIT}" NIB_PROBE_DIRTY="$<BOOL:${NIB_PROBE_DIRTY}>"
    NIB_PROBE_CONFIGURATION="$<CONFIG>")

# #1905: 本文のスクロールの 1 刻みの費用の probe（ADR 0082 の閉じた比較の範囲・正式なゲートの外）。
# 製品の BodyTextLayouts を結ぶので nib_perf_probes（performance_tests は ui_win32 に依存できない）
# ではなく nib_preview_probe と同じ土台に置く。替え玉のポートは tests/unit の inline の足場を借りる。
# 時刻は adapters の Win32TimingAdapter の節目だけ（ARC-007）。CTest に登録しない。
nenenib_target(nib_scroll_probe preview_tests EXECUTABLE tests/preview/ScrollProbe.cpp)
nenenib_link(nib_scroll_probe nenenib_core)
nenenib_link(nib_scroll_probe nenenib_application)
nenenib_link(nib_scroll_probe nenenib_adapters)
nenenib_link(nib_scroll_probe nenenib_window)
foreach(library IN ITEMS ole32 d2d1 dwrite)
    nenenib_system_link(nib_scroll_probe ${library})
endforeach()
target_include_directories(nib_scroll_probe PRIVATE "${CMAKE_SOURCE_DIR}/tests/unit")
target_compile_definitions(nib_scroll_probe PRIVATE
    NIB_PROBE_COMMIT="${NIB_PROBE_COMMIT}" NIB_PROBE_DIRTY="$<BOOL:${NIB_PROBE_DIRTY}>"
    NIB_PROBE_CONFIGURATION="$<CONFIG>")
