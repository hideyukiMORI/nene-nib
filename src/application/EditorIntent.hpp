#pragma once

#include "ActOnLinkCard.hpp"
#include "ActivateCommandChoice.hpp"
#include "AdjustFontSize.hpp"
#include "AnswerVimKeys.hpp"
#include "AutosaveTick.hpp"
#include "BeginFind.hpp"
#include "BeginGoToLine.hpp"
#include "BeginReplace.hpp"
#include "CancelCommand.hpp"
#include "CancelComposition.hpp"
#include "CancelSelection.hpp"
#include "CancelTextDrag.hpp"
#include "CaretMotionTick.hpp"
#include "ChangeSetting.hpp"
#include "CheckOutsideChanges.hpp"
#include "ChooseCompletion.hpp"
#include "ChooseContextMenu.hpp"
#include "ChooseSettingsChoice.hpp"
#include "ChooseSettingsPreset.hpp"
#include "ChooseStartEntry.hpp"
#include "ClickPreviewLink.hpp"
#include "ClipboardAction.hpp"
#include "CloseCompletion.hpp"
#include "CloseContextMenu.hpp"
#include "ClosePane.hpp"
#include "CloseSettings.hpp"
#include "CloseSettingsChoice.hpp"
#include "CloseTab.hpp"
#include "CloseVimKeys.hpp"
#include "CommandText.hpp"
#include "CommitText.hpp"
#include "CompletionNoteTick.hpp"
#include "ComposeText.hpp"
#include "CopyTabName.hpp"
#include "CycleFinderPreview.hpp"
#include "DeleteText.hpp"
#include "DiscardAutosave.hpp"
#include "DragTab.hpp"
#include "DragText.hpp"
#include "DropText.hpp"
#include "EditCommand.hpp"
#include "EndSession.hpp"
#include "ExpandAbbreviation.hpp"
#include "ExplorerKey.hpp"
#include "ExplorerRootChosen.hpp"
#include "FilterSettings.hpp"
#include "FirstFramePresented.hpp"
#include "FocusSettingsRow.hpp"
#include "FocusVimKeysAnswer.hpp"
#include "HistoryAction.hpp"
#include "HoldText.hpp"
#include "HoverExplorer.hpp"
#include "HoverPreviewTable.hpp"
#include "IdlePlayTick.hpp"
#include "InsertDateTime.hpp"
#include "InsertText.hpp"
#include "JumpSettingsSection.hpp"
#include "LanguageServerTick.hpp"
#include "MapTimeout.hpp"
#include "MoveCaret.hpp"
#include "NewLine.hpp"
#include "NewTab.hpp"
#include "NibrcCheckTick.hpp"
#include "OpenCommandPalette.hpp"
#include "OpenCompletion.hpp"
#include "OpenContextMenu.hpp"
#include "OpenCustomization.hpp"
#include "OpenDisplayLanguageList.hpp"
#include "OpenDocument.hpp"
#include "OpenDocumentFormatList.hpp"
#include "OpenExplorerMenu.hpp"
#include "OpenLanguageServerLog.hpp"
#include "OpenNibrcLine.hpp"
#include "OpenOperationList.hpp"
#include "OpenProjectSearch.hpp"
#include "OpenSettings.hpp"
#include "OpenSettingsChoice.hpp"
#include "OpenSnippetFolder.hpp"
#include "OpenTabList.hpp"
#include "OpenTabMenu.hpp"
#include "PasteCommand.hpp"
#include "PinTab.hpp"
#include "PlaceCaret.hpp"
#include "PointContextMenu.hpp"
#include "PointExplorer.hpp"
#include "PointMinimap.hpp"
#include "PointPreview.hpp"
#include "PointSettingsChoice.hpp"
#include "PointText.hpp"
#include "PointTitleBar.hpp"
#include "PreviewScrollSettled.hpp"
#include "PreviewTick.hpp"
#include "PrintDocument.hpp"
#include "QueryLanguage.hpp"
#include "ReadNibrc.hpp"
#include "RefreshAppearance.hpp"
#include "RefreshExplorer.hpp"
#include "RegisterShell.hpp"
#include "ReloadDocument.hpp"
#include "ReloadSnippets.hpp"
#include "ResizeExplorer.hpp"
#include "ResizePane.hpp"
#include "ResizeSplit.hpp"
#include "RestoreAutosave.hpp"
#include "RetabIndent.hpp"
#include "RevealTab.hpp"
#include "RevertSettings.hpp"
#include "RunDiagnosticCommand.hpp"
#include "RunExplorerAction.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"
#include "ScrollCompletion.hpp"
#include "ScrollExplorer.hpp"
#include "ScrollLines.hpp"
#include "ScrollPaletteList.hpp"
#include "ScrollPane.hpp"
#include "ScrollPreviewTable.hpp"
#include "ScrollSettings.hpp"
#include "ScrollSettingsChoice.hpp"
#include "ScrollTabs.hpp"
#include "ScrollVimKeys.hpp"
#include "SearchHop.hpp"
#include "SelectAll.hpp"
#include "SelectDisplay.hpp"
#include "SelectDocumentFormat.hpp"
#include "SelectEditMode.hpp"
#include "SelectLanguage.hpp"
#include "SelectSyntax.hpp"
#include "SetPreviewPlacement.hpp"
#include "SettingsChoiceTimeout.hpp"
#include "SettingsScrollSettled.hpp"
#include "SettleRecentTab.hpp"
#include "ShiftIndent.hpp"
#include "ShowVersion.hpp"
#include "SplitPane.hpp"
#include "StepCompletion.hpp"
#include "StepContextMenu.hpp"
#include "StepSettings.hpp"
#include "StoreVimRegister.hpp"
#include "SubmitCommand.hpp"
#include "SwitchPane.hpp"
#include "SwitchTab.hpp"
#include "TabTipTick.hpp"
#include "TitleBarWidth.hpp"
#include "ToggleBookmark.hpp"
#include "ToggleComment.hpp"
#include "ToggleExplorer.hpp"
#include "TogglePreview.hpp"
#include "TogglePreviewTask.hpp"
#include "ToggleRestoreWindow.hpp"
#include "ToggleRootBookmark.hpp"
#include "ToggleZen.hpp"
#include "TypeSettingsChoice.hpp"
#include "UnregisterShell.hpp"
#include "VimKeyPress.hpp"
#include "VisibleLines.hpp"
#include "WalkRecentTab.hpp"
#include "WindowActivated.hpp"
#include "WindowDeactivated.hpp"
#include "WorkCompleted.hpp"
#include "WrapAbbreviation.hpp"

#include <variant>

namespace nenenib::application
{
// 窓が出せる意図の閉じた和型（ARC-011 / CPP-002）。std::variant は CPP-006 が禁じる汎用データ
// バッグではなく、選択肢が全部見えている閉じた集合なので使える。増えたら std::visit の
// オーバーロード集合が足りずコンパイルが落ちる＝網羅性はここでも機械が守る（ADR 0009）。
using EditorIntent = std::variant<
    InsertText, MoveCaret, PlaceCaret, DeleteText, NewLine, SelectAll, CancelSelection,
    ClipboardAction, HistoryAction, ScrollLines, VisibleLines, SelectEditMode, VimKeyPress,
    RefreshAppearance, OpenDocument, SaveDocument, ComposeText, CommitText, CancelComposition,
    AdjustFontSize, CommandText, EditCommand, SubmitCommand, CancelCommand, PasteCommand,
    OpenCommandPalette, ActivateCommandChoice, SearchHop, StoreVimRegister, NewTab, SwitchTab,
    WalkRecentTab, SettleRecentTab, CloseTab, PointTitleBar, ScrollTabs, TitleBarWidth, OpenTabList,
    EndSession, WorkCompleted, AutosaveTick, RestoreAutosave, DiscardAutosave, ToggleBookmark,
    OpenOperationList, PointText, SelectDisplay, SelectLanguage, SelectSyntax, ScrollPaletteList,
    SplitPane, SwitchPane, ClosePane, ScrollPane, TogglePreview, PreviewTick, TogglePreviewTask,
    ToggleExplorer, ExplorerKey, PointExplorer, ScrollExplorer, ExplorerRootChosen, ResizeExplorer,
    HoverExplorer, LanguageServerTick, MapTimeout, InsertDateTime, SelectDocumentFormat,
    OpenDocumentFormatList, OpenDisplayLanguageList, BeginFind, BeginGoToLine, BeginReplace,
    SetPreviewPlacement, PointPreview, PrintDocument, RegisterShell, UnregisterShell, PinTab,
    FirstFramePresented, ChooseStartEntry, PointMinimap, ShowVersion, OpenProjectSearch,
    OpenContextMenu, PointContextMenu, StepContextMenu, ChooseContextMenu, CloseContextMenu,
    CycleFinderPreview, TabTipTick, OpenCompletion, StepCompletion, ChooseCompletion,
    CloseCompletion, ScrollCompletion, QueryLanguage, WindowDeactivated, OpenSettings,
    CloseSettings, RevertSettings, StepSettings, ChangeSetting, ChooseSettingsPreset,
    FilterSettings, JumpSettingsSection, FocusSettingsRow, ScrollSettings, OpenTabMenu, CopyTabName,
    RevealTab, ClickPreviewLink, ActOnLinkCard, ScrollPreviewTable, HoverPreviewTable,
    PreviewScrollSettled, RunDiagnosticCommand, ResizeSplit, ResizePane, OpenLanguageServerLog,
    CaretMotionTick, OpenSettingsChoice, PointSettingsChoice, ScrollSettingsChoice,
    ChooseSettingsChoice, CloseSettingsChoice, TypeSettingsChoice, SettingsChoiceTimeout,
    ToggleRootBookmark, ExpandAbbreviation, WrapAbbreviation, ToggleRestoreWindow, ReloadDocument,
    IdlePlayTick, WindowActivated, RefreshExplorer, RunExplorerAction, OpenExplorerMenu,
    ToggleComment, RetabIndent, HoldText, DragText, DropText, CancelTextDrag, ShiftIndent,
    OpenSnippetFolder, ReloadSnippets, CheckOutsideChanges, SaveEveryTab, ToggleZen,
    CompletionNoteTick, ReadNibrc, DragTab, OpenCustomization, NibrcCheckTick, OpenNibrcLine,
    AnswerVimKeys, FocusVimKeysAnswer, ScrollVimKeys, CloseVimKeys, SettingsScrollSettled>;
} // namespace nenenib::application
