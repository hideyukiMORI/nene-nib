#pragma once

#include "AppearancePort.hpp"
#include "AutosavePort.hpp"
#include "BellPort.hpp"
#include "BookmarkPort.hpp"
#include "ClipboardPort.hpp"
#include "ClockPort.hpp"
#include "CodePagePort.hpp"
#include "DocumentReadPort.hpp"
#include "FileEntryPort.hpp"
#include "FilePort.hpp"
#include "FileStampPort.hpp"
#include "FolderBookmarkPort.hpp"
#include "FolderPort.hpp"
#include "FontFamilyPort.hpp"
#include "HistoryPort.hpp"
#include "ImagePort.hpp"
#include "LanguageRootPort.hpp"
#include "LanguageServerPort.hpp"
#include "LanguageServerSearchPort.hpp"
#include "LinkOpenPort.hpp"
#include "MarkdownPort.hpp"
#include "NibrcPort.hpp"
#include "PreviewPort.hpp"
#include "PrintPort.hpp"
#include "ProjectSearchPort.hpp"
#include "RevealPort.hpp"
#include "SessionPort.hpp"
#include "SettingsPort.hpp"
#include "ShellRegistrationPort.hpp"
#include "SnippetPort.hpp"
#include "StartListPort.hpp"
#include "TextLayoutPort.hpp"
#include "ThemePort.hpp"
#include "TypingSoundPort.hpp"
#include "UiLanguagePort.hpp"
#include "WindowPlacementPort.hpp"

namespace nenenib::application
{
// 合成ルートが結ぶ借用。具象 adapter と寿命は合成ルートが所有する（ADR 0020）。
struct EditorPorts
{
    const AppearancePort &appearance;
    ClipboardPort &clipboard;
    FilePort &files;
    CodePagePort &code_pages;
    SettingsPort &settings;
    ThemePort &themes;
    SessionPort &session;
    HistoryPort &history;
    // 同じフォルダを裏で読む（ADR 0062 の決定 10）。
    FolderPort &folders;
    BookmarkPort &bookmarks;
    // フォルダの明示登録 folders.v1（ADR 0198 の決定 1）。Ctrl+P の面を開くときと付け外しのとき
    // だけ呼ぶ。
    FolderBookmarkPort &folder_bookmarks;
    TextLayoutPort &text_layouts;
    // 未保存の編集を裏で退避する（ADR 0137 の決定 4）。
    AutosavePort &autosave;
    // `:set guifont=` の補完の字体の一覧（#597・D58）。
    FontFamilyPort &fonts;
    // 入力行の確定とファイル操作の断りで鳴らす（ADR 0153 の決定 4）。
    BellPort &bell;
    // Markdown のプレビューを裏で解析する（ADR 0155 の決定 5）。
    MarkdownPort &markdown;
    // 文書を開く道の読み（ADR 0159 の決定 1）。開く道だけが呼び、ほかの読みは files のまま。
    DocumentReadPort &reads;
    // 言語サーバーと話す口（ADR 0160 の決定 1）。設定の lsp がオフなら呼ばない（決定 9）。
    LanguageServerPort &language_server;
    // 現在時刻（ADR 0175 の決定 1）。F5 の日時の挿入だけが呼ぶ（決定 4）。名前の `clock` は
    // ARC-007 の字句検査（nondeterministicNames）が adapters の外で拒むので wall_clock にする。
    ClockPort &wall_clock;
    // 印刷（ADR 0177 の決定 2）。意図 PrintDocument だけが呼ぶ。
    PrintPort &print;
    // Windows のエクスプローラーへの登録（ADR 0178 の決定 1）。登録の 2 つの操作だけが呼び、起動と
    // 静かな道では呼ばない（決定 4）。
    ShellRegistrationPort &shell_registration;
    // Markdown プレビューの画像を裏で読む（ADR 0155 の追補 53・施主決定 D79）。プレビューが開いてい
    // る間だけ呼ぶ。
    ImagePort &images;
    // 起動画面の履歴とブックマークを裏で 1 回読む（ADR 0172 の決定 3）。
    // 最初の frame の後に起動画面が出ているときだけ呼ぶ。
    StartListPort &start_lists;
    // OS の表示言語の観測（ADR 0123 の追補 2026-11-13 の決定 2）。起動の 1 回と `:set language=`
    // のときだけ呼ぶ。
    UiLanguagePort &ui_language;
    // プロジェクトの全文検索を裏で行う（ADR 0167 の決定 4）。Ctrl+P の面が `!` の出どころの間だけ
    // 呼び、打鍵・切り替え・保存・起動・開くの道では呼ばない（決定 7）。
    ProjectSearchPort &project_search;
    // 探して見る面のプレビューの窓の読み（ADR 0189 の決定 4）。
    PreviewPort &previews;
    // エクスプローラーでファイルを選んだ状態でフォルダを開かせる（ADR 0078 の追補 #1790）。
    // 「エクスプローラーで場所を開く」とその後の合図だけが呼び、起動・開く・切り替え・保存・打鍵の
    // 道では呼ばない。
    RevealPort &reveal;
    // プレビューのリンク（web と mail）を OS の既定の道に渡す（施主決定 D105・#1869 の段 L2）。
    // 札で開くときと、頼んだ後の合図のときだけ呼ぶ。
    LinkOpenPort &links;
    // 言語サーバーの root を文書のフォルダから上へ印で探す（ADR 0161 の 2026-11-22 の追補・段
    // S3）。 lsp がオンで命令のある言語の文書の root
    // がまだ分からないときと、頼んだ後の合図のときだけ 呼ぶ（オフなら呼ばない・D60）。
    LanguageRootPort &language_roots;
    // PC の中の言語サーバーを裏で探す（LSP 段 S4・#1945）。設定の面を開いたときと、頼んだ後の合図の
    // ときだけ呼び、起動・開く・切り替え・保存・打鍵の道では呼ばない。
    LanguageServerSearchPort &language_server_search;
    // 窓の位置と大きさの記録 window.v1（ADR 0199 の決定 1）。起動の 1 回・窓が閉じるとき・
    // 「覚えるか」を切り替えたときだけ呼ぶ。
    WindowPlacementPort &window_placement;
    // エクスプローラーのファイル操作（#1014・ADR 0204 の決定 5）。面の鍵・F1 の一覧・木のメニューの
    // 操作と、ごみ箱へ送った後の合図のときだけ呼び、起動・開く・切り替え・保存・打鍵の道では呼ばない。
    FileEntryPort &file_entries;
    // 自分で登録するスニペットのフォルダ（ADR 0205 の決定 1・2）。補完の面を最初に開くとき・F1 の
    // 2 つの操作のときと、頼んだ後の合図のときだけ呼び、起動・開く・切り替え・保存・打鍵の道では
    // 呼ばない。
    SnippetPort &snippets;
    // 開いているファイルの印を裏で読む（ADR 0202 の決定 2・段 2）。窓が前面に戻った合図・
    // `:checktime` と、頼んだ後の合図のときだけ呼び、起動・開く・切り替え・保存・打鍵の道では
    // 呼ばない（決定 9）。
    FileStampPort &stamps;
    // 手で書くカスタマイズのファイル `.nibrc`（ADR 0206 の決定 2・#2373）。起動の合図 ReadNibrc の
    // 1 回だけ呼び、開く・切り替え・保存・打鍵の道では呼ばない。
    NibrcPort &nibrc;
    // タイプライターの音（ADR 0211）。設定の `features=typewriter` がオンの
    // 間だけ呼び、既定のオフではどの道でも呼ばない。
    TypingSoundPort &typing_sound;
};
} // namespace nenenib::application
