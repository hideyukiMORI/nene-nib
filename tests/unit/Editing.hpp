#pragma once

#include "Appearance.hpp"
#include "Distribution.hpp"
#include "EditorController.hpp"
#include "EditorPorts.hpp"
#include "OpenDocument.hpp"
#include "ScriptedAppearance.hpp"
#include "ScriptedAutosave.hpp"
#include "ScriptedBell.hpp"
#include "ScriptedBookmarks.hpp"
#include "ScriptedClipboard.hpp"
#include "ScriptedClock.hpp"
#include "ScriptedCodePages.hpp"
#include "ScriptedDocumentReads.hpp"
#include "ScriptedFileEntries.hpp"
#include "ScriptedFileStamps.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedFolderBookmarks.hpp"
#include "ScriptedFolders.hpp"
#include "ScriptedFonts.hpp"
#include "ScriptedHistory.hpp"
#include "ScriptedImages.hpp"
#include "ScriptedLanguageRoots.hpp"
#include "ScriptedLanguageServer.hpp"
#include "ScriptedLanguageServerSearch.hpp"
#include "ScriptedLinkOpen.hpp"
#include "ScriptedMarkdown.hpp"
#include "ScriptedNibrc.hpp"
#include "ScriptedPreview.hpp"
#include "ScriptedPrinter.hpp"
#include "ScriptedProjectSearch.hpp"
#include "ScriptedReveal.hpp"
#include "ScriptedSession.hpp"
#include "ScriptedSettings.hpp"
#include "ScriptedShellRegistration.hpp"
#include "ScriptedSnippets.hpp"
#include "ScriptedStartLists.hpp"
#include "ScriptedTextLayouts.hpp"
#include "ScriptedThemes.hpp"
#include "ScriptedTypingSound.hpp"
#include "ScriptedUiLanguage.hpp"
#include "ScriptedWindowPlacement.hpp"
#include "ThemeCatalog.hpp"
#include "TypingSoundMaterial.hpp"

#include <functional>
#include <optional>
#include <utility>
#include <vector>

namespace nenenib::tests
{
using nenenib::application::EditorController;

// ポートと controller をまとめて持つ足場。参照を握る controller より先にポートを宣言する。
class Editing final
{
  public:
    explicit Editing(SettingsReading reading = std::nullopt,
                     nenenib::core::ThemeCatalog themes = nenenib::core::ThemeCatalog::builtins())
        : settings_(std::move(reading)), themes_(std::move(themes)),
          controller_(ports(), nenenib::core::Distribution::unpackaged,
                      nenenib::core::TypingSoundMaterial::included)
    {
    }

    // OS の表示言語の観測を置いてから controller を作る口（ADR 0123 の追補 2026-11-13・#1019）。
    Editing(SettingsReading reading, std::optional<nenenib::core::DisplayLanguage> observed)
        : settings_(std::move(reading)), ui_language_(observed),
          controller_(ports(), nenenib::core::Distribution::unpackaged,
                      nenenib::core::TypingSoundMaterial::included)
    {
    }

    // 製品の形を名指しして controller を作る口（ADR 0178 の追補 #1809）。Store 版の試験は値を渡す
    // だけで、OS を偽装しない。
    explicit Editing(nenenib::core::Distribution distribution)
        : controller_(ports(), distribution, nenenib::core::TypingSoundMaterial::included)
    {
    }

    // このビルドにタイプライターの音が入っているかを名指しする口（ADR 0211 の決定 1）。
    Editing(SettingsReading reading, nenenib::core::TypingSoundMaterial typing_sounds)
        : settings_(std::move(reading)),
          controller_(ports(), nenenib::core::Distribution::unpackaged, typing_sounds)
    {
    }

    // 起動で前回のタブを戻す契約の口（ADR 0059 の決定 6）。一覧の読みと、controller が起動のときに
    // 読むファイルを仕込んでから controller を作る。
    Editing(SessionReading listed, const std::function<void(ScriptedFiles &)> &prepare)
        : session_(std::move(listed)),
          controller_(prepared_ports(prepare), nenenib::core::Distribution::unpackaged,
                      nenenib::core::TypingSoundMaterial::included)
    {
    }

    // 設定と前回のタブの一覧の両方を仕込んで controller を作る口（言語サーバーをオンにして、まだ
    // 読んでいないタブを持つ形・#1834）。
    Editing(SettingsReading reading, SessionReading listed,
            const std::function<void(ScriptedFiles &)> &prepare)
        : settings_(std::move(reading)), session_(std::move(listed)),
          controller_(prepared_ports(prepare), nenenib::core::Distribution::unpackaged,
                      nenenib::core::TypingSoundMaterial::included)
    {
    }

    // 起動の引数と前回のタブの一覧で controller を作る口（ADR 0159 の追補 1・4）。ファイルと読みの
    // 替え玉（裏へ回す境目）を仕込んでから controller を作る。
    Editing(SessionReading listed, const std::vector<nenenib::application::OpenDocument> &initial,
            const std::function<void(ScriptedFiles &, ScriptedDocumentReads &)> &prepare)
        : session_(std::move(listed)),
          controller_(prepared_reads(prepare), nenenib::core::Distribution::unpackaged,
                      nenenib::core::TypingSoundMaterial::included, initial)
    {
    }

    [[nodiscard]] ScriptedSettings &settings() noexcept
    {
        return settings_;
    }

    [[nodiscard]] EditorController &controller() noexcept
    {
        return controller_;
    }

    [[nodiscard]] ScriptedClipboard &clipboard() noexcept
    {
        return clipboard_;
    }

    [[nodiscard]] ScriptedAppearance &appearance() noexcept
    {
        return appearance_;
    }

    [[nodiscard]] ScriptedFiles &files() noexcept
    {
        return files_;
    }

    [[nodiscard]] ScriptedSession &session() noexcept
    {
        return session_;
    }

    [[nodiscard]] ScriptedHistory &history() noexcept
    {
        return history_;
    }

    [[nodiscard]] ScriptedBookmarks &bookmarks() noexcept
    {
        return bookmarks_;
    }

    [[nodiscard]] ScriptedFolderBookmarks &folder_bookmarks() noexcept
    {
        return folder_bookmarks_;
    }

    [[nodiscard]] ScriptedDocumentReads &reads() noexcept
    {
        return reads_;
    }
    [[nodiscard]] ScriptedFolders &folders() noexcept
    {
        return folders_;
    }

    [[nodiscard]] ScriptedCodePages &code_pages() noexcept
    {
        return code_pages_;
    }

    [[nodiscard]] ScriptedTextLayouts &text_layouts() noexcept
    {
        return text_layouts_;
    }

    [[nodiscard]] ScriptedAutosave &autosave() noexcept
    {
        return autosave_;
    }

    [[nodiscard]] ScriptedFonts &fonts() noexcept
    {
        return fonts_;
    }

    [[nodiscard]] ScriptedBell &bell() noexcept
    {
        return bell_;
    }

    [[nodiscard]] ScriptedMarkdown &markdown() noexcept
    {
        return markdown_;
    }

    [[nodiscard]] ScriptedLanguageServer &language_server() noexcept
    {
        return language_server_;
    }

    [[nodiscard]] ScriptedClock &wall_clock() noexcept
    {
        return wall_clock_;
    }

    [[nodiscard]] ScriptedImages &images() noexcept
    {
        return images_;
    }

    [[nodiscard]] ScriptedStartLists &start_lists() noexcept
    {
        return start_lists_;
    }

    [[nodiscard]] ScriptedUiLanguage &ui_language() noexcept
    {
        return ui_language_;
    }

    [[nodiscard]] ScriptedPrinter &printer() noexcept
    {
        return printer_;
    }
    [[nodiscard]] ScriptedShellRegistration &shell_registration() noexcept
    {
        return shell_registration_;
    }
    [[nodiscard]] ScriptedProjectSearch &project_search() noexcept
    {
        return project_search_;
    }
    [[nodiscard]] ScriptedPreview &previews() noexcept
    {
        return previews_;
    }
    [[nodiscard]] ScriptedReveal &reveal() noexcept
    {
        return reveal_;
    }
    [[nodiscard]] ScriptedLinkOpen &links() noexcept
    {
        return links_;
    }
    [[nodiscard]] ScriptedLanguageRoots &language_roots() noexcept
    {
        return language_roots_;
    }
    [[nodiscard]] ScriptedLanguageServerSearch &language_server_search() noexcept
    {
        return language_server_search_;
    }
    [[nodiscard]] ScriptedThemes &themes() noexcept
    {
        return themes_;
    }
    [[nodiscard]] ScriptedWindowPlacement &window_placement() noexcept
    {
        return window_placement_;
    }
    [[nodiscard]] ScriptedFileEntries &file_entries() noexcept
    {
        return file_entries_;
    }
    [[nodiscard]] ScriptedSnippets &snippets() noexcept
    {
        return snippets_;
    }
    [[nodiscard]] ScriptedFileStamps &stamps() noexcept
    {
        return stamps_;
    }
    [[nodiscard]] ScriptedNibrc &nibrc() noexcept
    {
        return nibrc_;
    }
    [[nodiscard]] ScriptedTypingSound &typing_sound() noexcept
    {
        return typing_sound_;
    }

  private:
    [[nodiscard]] nenenib::application::EditorPorts
    prepared_reads(const std::function<void(ScriptedFiles &, ScriptedDocumentReads &)> &prepare)
    {
        return prepared_ports([&](ScriptedFiles &files) { prepare(files, reads_); });
    }

    // controller より先に宣言したポートは、この時点でもう出来ている。
    [[nodiscard]] nenenib::application::EditorPorts
    prepared_ports(const std::function<void(ScriptedFiles &)> &prepare)
    {
        prepare(files_);
        return ports();
    }

    [[nodiscard]] nenenib::application::EditorPorts ports()
    {
        return nenenib::application::EditorPorts{appearance_,
                                                 clipboard_,
                                                 files_,
                                                 code_pages_,
                                                 settings_,
                                                 themes_,
                                                 session_,
                                                 history_,
                                                 folders_,
                                                 bookmarks_,
                                                 folder_bookmarks_,
                                                 text_layouts_,
                                                 autosave_,
                                                 fonts_,
                                                 bell_,
                                                 markdown_,
                                                 reads_,
                                                 language_server_,
                                                 wall_clock_,
                                                 printer_,
                                                 shell_registration_,
                                                 images_,
                                                 start_lists_,
                                                 ui_language_,
                                                 project_search_,
                                                 previews_,
                                                 reveal_,
                                                 links_,
                                                 language_roots_,
                                                 language_server_search_,
                                                 window_placement_,
                                                 file_entries_,
                                                 snippets_,
                                                 stamps_,
                                                 nibrc_,
                                                 typing_sound_};
    }

    ScriptedAppearance appearance_{Reading{Appearance::dark}};
    ScriptedClipboard clipboard_;
    ScriptedFiles files_;
    ScriptedCodePages code_pages_;
    ScriptedSettings settings_;
    ScriptedThemes themes_;
    ScriptedSession session_;
    ScriptedHistory history_;
    ScriptedFolders folders_;
    ScriptedBookmarks bookmarks_;
    ScriptedFolderBookmarks folder_bookmarks_;
    ScriptedTextLayouts text_layouts_;
    ScriptedAutosave autosave_;
    ScriptedFonts fonts_;
    ScriptedBell bell_;
    ScriptedMarkdown markdown_;
    ScriptedDocumentReads reads_{files_, code_pages_};
    ScriptedLanguageServer language_server_;
    ScriptedClock wall_clock_;
    ScriptedPrinter printer_;
    ScriptedShellRegistration shell_registration_;
    ScriptedImages images_;
    ScriptedStartLists start_lists_;
    ScriptedUiLanguage ui_language_;
    ScriptedProjectSearch project_search_;
    ScriptedPreview previews_;
    ScriptedReveal reveal_;
    ScriptedLinkOpen links_;
    ScriptedLanguageRoots language_roots_;
    ScriptedLanguageServerSearch language_server_search_;
    ScriptedWindowPlacement window_placement_;
    ScriptedFileEntries file_entries_;
    ScriptedSnippets snippets_;
    ScriptedFileStamps stamps_;
    ScriptedNibrc nibrc_;
    ScriptedTypingSound typing_sound_;
    EditorController controller_;
};
} // namespace nenenib::tests
