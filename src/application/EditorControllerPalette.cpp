#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "BookmarkPlace.hpp"
#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "CommandEdit.hpp"
#include "CommandPalette.hpp"
#include "DisplayText.hpp"
#include "DocumentFormat.hpp"
#include "DocumentFormatKind.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExResult.hpp"
#include "FileBookmarkEdit.hpp"
#include "FileFailure.hpp"
#include "FileFolder.hpp"
#include "FinderPreview.hpp"
#include "FolderRequest.hpp"
#include "PaletteFolder.hpp"
#include "PaletteMarks.hpp"
#include "PaletteMode.hpp"
#include "PaletteOrigin.hpp"
#include "SaveState.hpp"
#include "TabTitle.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UnlistedExtensions.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
using detail::composition_view_of;
using detail::tab_views;

bool EditorController::command_palette_active() const noexcept
{
    const auto &input = state_.command_input();
    return input.has_value() && std::holds_alternative<core::CommandPalette>(input.value());
}

std::optional<CommandPaletteView> EditorController::command_palette_view() const
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return std::nullopt;
    }
    if (const auto *palette = std::get_if<core::CommandPalette>(&input.value()))
    {
        // 載せるのは見えている行の窓だけ（ADR 0062 の決定 2）。全件は写さない。窓の先頭は面の
        // 状態（ADR 0150 の決定 1）。
        const auto first = palette->first();
        // 全文検索の面は当たりの行の表示値も同じ窓で載せる（ADR 0167 の決定 5・段 G3 の 2
        // 段の行）。
        auto project = project_search_view();
        const auto placement =
            core::palette_placement(palette->scope(), state_.settings().finder_preview);
        auto hit_rows = project.has_value() ? project_hit_rows(first, palette->visible())
                                            : std::vector<core::ProjectHitRow>{};
        CommandPaletteView view{palette->rows(first, palette->visible()),
                                first,
                                palette->selected(),
                                palette->count(),
                                std::nullopt,
                                std::move(project),
                                std::move(hit_rows),
                                placement,
                                preview_drawn(placement) ? preview_snippet(*palette) : std::nullopt,
                                {},
                                palette_empty_line(palette->scope()),
                                palette_subject(palette->scope())};
        fill_palette_hint(view, *palette);
        return view;
    }
    return std::nullopt;
}

// 記号の案内は入力が空で、入力行が変換中でないときだけ（ADR 0060 の決定 9）。1 文字でも打てば消え、
// 変換を始めても消える（長い変換の文字列に重ねない）。診断の記号は LSP がオンのときだけで、文と組の
// 境目は同じオン・オフで作る（ADR 0060 の 2026-11-22 の追補）。
void EditorController::fill_palette_hint(CommandPaletteView &view,
                                         const core::CommandPalette &palette) const
{
    if (!palette.input().text().empty() || command_composed().has_value())
    {
        return;
    }
    const bool language_server = state_.settings().lsp;
    view.hint = core::palette_mark_hint(state_.display_language(), language_server);
    view.hint_starts = core::palette_mark_hint_starts(state_.display_language(), language_server);
}

void EditorController::accept(const ScrollPaletteList &intent)
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return;
    }
    if (const auto *palette = std::get_if<core::CommandPalette>(&input.value()))
    {
        state_ = state_.with_command_input(palette->scrolled(intent.lines));
    }
}

void EditorController::accept(const OpenCommandPalette &)
{
    if (state_.composition().has_value())
    {
        return;
    }
    // 開いている面の Ctrl+P は前の候補（zsh / Vim と同じ）。閉じるのは Esc（ADR 0150 の決定 2）。
    if (command_palette_active())
    {
        accept(EditCommand{core::CommandEdit::complete_previous});
        return;
    }
    open_palette("", 0);
}

// 開いている間の OpenTabList は閉じる（ADR 0057 の決定 7）。
void EditorController::accept(const OpenTabList &)
{
    if (state_.composition().has_value())
    {
        return;
    }
    if (command_palette_active())
    {
        accept(CancelCommand{});
        return;
    }
    run_palette_request(core::ExPaletteRequest{core::PaletteScope::tabs, {}});
}

// 開いている入力行（検索の preview も）は取消と同じ道で閉じてから開く（ADR 0078 の決定 9）。
// 打った Esc ではないので録画に `<Esc>` を積まない（#1528 のレビュー L2）。
void EditorController::accept(const OpenOperationList &)
{
    if (state_.composition().has_value())
    {
        return;
    }
    if (command_line_active())
    {
        cancel_command_input();
    }
    run_palette_request(core::ExPaletteRequest{core::PaletteScope::operations, {}});
}

// 表示言語の候補の面（ADR 0123 の追補 2026-11-13 の決定 8）。Ctrl+P の面を `:set language=` の
// 入力で開き、Ex の候補の 4 つ（説明つき）を見せる。選ぶと `:set language=<名前>` と同じ 1 本。
// 開いている入力行は取消と同じ道で閉じてから開く（録画に `<Esc>` を積まない）。
void EditorController::accept(const OpenDisplayLanguageList &)
{
    if (state_.composition().has_value())
    {
        return;
    }
    if (command_line_active())
    {
        cancel_command_input();
    }
    run_palette_request(core::ExPaletteRequest{core::PaletteScope::commands, "set language="});
}

// 保存の形の候補の面（ADR 0010 の追補 #1049 の決定 2 の (a)・(c)）。Ctrl+P の面の部品に、出どころ
// document_format の候補だけを渡して空の入力で開く（記号の表には載せない）。同じフォルダは読まず、
// 前の面の読みの券は進めて捨てる。選択は今の値。開いている入力行は取消と同じ道で閉じてから開く
// （録画に `<Esc>` を積まない）。
void EditorController::accept(const OpenDocumentFormatList &intent)
{
    if (state_.composition().has_value())
    {
        return;
    }
    if (command_line_active())
    {
        cancel_command_input();
    }
    static_cast<void>(receive_folders());
    focus_explorer(false);
    palette_folder_ = PaletteFolder{++folder_tickets_, {}, 0, false};
    auto [entries, current] = format_choices(intent.kind);
    state_ = state_.with_command_input(
        core::CommandPalette::opened(entries, "",
                                     core::PaletteMode{state_.mode(), context_menu_mode(),
                                                       distribution_, state_.settings().vim_keys},
                                     core::CommandLine::empty(state_.themes())
                                         .with_language(state_.display_language())
                                         .with_typing_sounds(typing_sound_material_))
            .selected_at(current));
}

namespace
{
// 候補の行の名前と、確定する Ex の命令（`:set fenc=` `:set ff=` と同じ 1 本）。
[[nodiscard]] std::string_view format_label(core::TextEncoding encoding) noexcept
{
    return core::encoding_label(encoding);
}

[[nodiscard]] std::string_view format_label(core::LineEnding ending) noexcept
{
    return core::line_ending_label(ending);
}

[[nodiscard]] std::string format_command(core::TextEncoding encoding)
{
    return "set fileencoding=" + std::string(core::encoding_option_name(encoding));
}

[[nodiscard]] std::string format_command(core::LineEnding ending)
{
    return "set fileformat=" + std::string(core::line_ending_option_name(ending));
}

// 保存の形の候補の列と、今の値の候補の位置。
template <typename Value, std::size_t Count>
[[nodiscard]] std::pair<std::vector<core::CommandChoice>, std::size_t>
listed_formats(const std::array<Value, Count> &values, Value current,
               core::DisplayLanguage language)
{
    std::vector<core::CommandChoice> entries;
    std::size_t position = 0;
    for (const Value value : values)
    {
        const bool chosen = value == current;
        position = chosen ? entries.size() : position;
        entries.push_back(core::CommandChoice{
            core::DisplayText::parse(format_label(value)).value(),
            format_command(value),
            core::CommandChoiceKind::execute,
            chosen ? std::optional{core::DisplayText::parse(
                                       core::ui_text(core::UiMessage::palette_current_format,
                                                     language))
                                       .value()}
                   : std::nullopt,
            core::PaletteOrigin::document_format,
            std::nullopt,
            {}});
    }
    return {std::move(entries), position};
}
} // namespace

// 候補は閉じた enum の全部（面の順は core の表）で、今の値に印を付ける。
std::pair<std::vector<core::CommandChoice>, std::size_t>
EditorController::format_choices(core::DocumentFormatKind kind) const
{
    const Document &document = state_.document();
    switch (kind)
    {
    case core::DocumentFormatKind::encoding:
        return listed_formats(core::text_encodings, document.encoding, state_.display_language());
    case core::DocumentFormatKind::line_ending:
        return listed_formats(core::line_endings,
                              save_line_ending_of(document, state_.line_ending()),
                              state_.display_language());
    }
    std::unreachable();
}

// 面を開く（ADR 0062 の決定 14）。前の面のときに届いて残った分は collect で捨てる（たまりが空で
// ないと次の列挙の合図が来ない）。券を進めてから頼むので、前の面の分は券で見分けて捨てられる。
// エクスプローラーの分は捨てずに木へ写し、面は 1 つずつなので焦点は本文へ戻す（ADR 0162 の決定
// 4・5）。
void EditorController::open_palette(std::string_view input, std::size_t selected)
{
    static_cast<void>(receive_folders());
    focus_explorer(false);
    // ファイルとフォルダの登録は面を開くときに 1 回ずつ同期で読む（ADR 0063・ADR 0198 の決定 2）。
    const auto bookmarks = ports_.bookmarks.read();
    const auto folders = ports_.folder_bookmarks.read();
    auto entries =
        palette_entries(bookmarks.value_or(FileBookmarks{}), folders.value_or(FolderBookmarks{}));
    append_diagnostic_choices(entries);
    // 今の文書のマーク（#1932・ADR 0197 の決定 2）。
    append_mark_choices(entries);
    // 参照と記号の候補は `&` `%` を見せるときにだけ作る（settle_listed_answers・#1958 の R1）。
    reset_listed_answers();
    request_folder(entries);
    state_ = state_.with_command_input(
        core::CommandPalette::opened(std::move(entries), input,
                                     core::PaletteMode{state_.mode(), context_menu_mode(),
                                                       distribution_, state_.settings().vim_keys},
                                     core::CommandLine::empty(state_.themes())
                                         .with_fonts(given_fonts())
                                         .with_language(state_.display_language())
                                         .with_typing_sounds(typing_sound_material_))
            .selected_at(selected));
    if (!bookmarks || !folders)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_bookmarks_unreadable));
    }
    // `:grep` と Ctrl+Shift+F は入力 `!` で開くので、開いた面の検索語をここで頼む（ADR 0167 の
    // 決定 1・意図の出口を通らない harness の道も同じ）。
    settle_project_search();
    // `&` `%` で開いた一覧の候補も同じ（#1958）。
    settle_listed_answers();
}

void EditorController::request_folder(const std::vector<core::CommandChoice> &entries)
{
    palette_folder_ = PaletteFolder{++folder_tickets_, {}, 0, false};
    const auto &path = state_.document().path;
    if (!path.has_value())
    {
        return;
    }
    const auto folder = core::folder_of(path.value());
    if (!folder.has_value())
    {
        return;
    }
    palette_folder_.listed = listed_in_folder(folder.value(), entries);
    ports_.folders.list(FolderRequest{folder.value(), palette_folder_.ticket});
    // port は前の要求をやめるので、読みかけのエクスプローラーの控えは止まった読みとして戻す（読み
    // 直しは控えの先頭へ・手で頼んだ印も戻す・#2282）。開いたまま読んでいないフォルダは、面の仕事が
    // 終わった後に request_explorer_folder が頼み直す（ADR 0162 の決定 5）。
    folder_live_ = palette_folder_.ticket;
    requeue_stopped_explorer_folder();
}

// 面を開いている間はタブも履歴も変わらないので、開くときに 1 回だけ作る（ADR 0062 の決定 15）。
// 比べるのはファイルのあるフォルダと頼んだフォルダで、比べ方は FilePort が OS の規則で決める。
std::vector<core::FilePath>
EditorController::listed_in_folder(const core::FilePath &folder,
                                   const std::vector<core::CommandChoice> &entries) const
{
    std::vector<core::FilePath> listed;
    // path は optional か expected（どちらも値が無ければ数えない）。
    const auto keep = [&](const auto &path)
    {
        if (path.has_value() && in_folder(path.value(), folder))
        {
            listed.push_back(path.value());
        }
    };
    for (const core::CommandChoice &entry : entries)
    {
        if (entry.kind == core::CommandChoiceKind::open)
        {
            keep(core::FilePath::parse(entry.command));
        }
    }
    return listed;
}

bool EditorController::in_folder(const core::FilePath &path, const core::FilePath &folder) const
{
    const auto home = core::folder_of(path);
    return home.has_value() && ports_.files.same_file(home.value(), folder);
}

// 名前と場所は履歴の候補と同じ作り方、確定はパスの文字列（open_listed へ写す）。
void EditorController::append_folder_choices(const std::vector<core::FilePath> &files,
                                             std::vector<core::CommandChoice> &choices) const
{
    for (const core::FilePath &file : files)
    {
        if (!core::folder_lists(file.file_name()) ||
            std::ranges::any_of(palette_folder_.listed, [&](const core::FilePath &shown)
                                { return ports_.files.same_file(shown, file); }))
        {
            continue;
        }
        choices.push_back(core::CommandChoice{core::tab_title_for(file, core::SaveState::saved),
                                              std::string(file.text()),
                                              core::CommandChoiceKind::open,
                                              core::tab_folder_for(file),
                                              core::PaletteOrigin::folder,
                                              std::nullopt,
                                              {}});
    }
}

// ファイルの候補はパスを持つopenの1本。無題だけはパスが無いのでtabnextを使う（ADR 0063）。
std::vector<core::CommandChoice>
EditorController::palette_tabs(const FileBookmarks &bookmarks) const
{
    const auto views = tab_views(state_, active_document_view());
    std::vector<core::CommandChoice> entries;
    entries.reserve(views.size() + bookmarks.files.size());
    for (std::size_t index = 0; index < views.size(); ++index)
    {
        const DocumentView &view = views.at(index);
        const bool named = view.path.has_value();
        const bool marked = named && bookmarks_contain(bookmarks, view.path.value(), ports_.files);
        entries.push_back(core::CommandChoice{
            view.title,
            named ? std::string(view.path.value().text()) : "tabnext " + std::to_string(index + 1),
            named ? core::CommandChoiceKind::open : core::CommandChoiceKind::execute,
            core::tab_folder_for(view.path),
            marked ? core::PaletteOrigin::bookmarked_tab : core::PaletteOrigin::tab,
            std::nullopt,
            {}});
    }
    return entries;
}

void EditorController::append_bookmark_choices(const FileBookmarks &bookmarks,
                                               std::vector<core::CommandChoice> &entries) const
{
    FileBookmarks listed;
    for (const core::FilePath &path : bookmarks.files)
    {
        if (!open_tab_of(path).has_value() && !bookmarks_contain(listed, path, ports_.files))
        {
            entries.push_back(core::CommandChoice{core::tab_title_for(path, core::SaveState::saved),
                                                  std::string(path.text()),
                                                  core::CommandChoiceKind::open,
                                                  core::tab_folder_for(path),
                                                  core::PaletteOrigin::bookmark,
                                                  std::nullopt,
                                                  {}});
            listed.files.push_back(path);
        }
    }
}

// 名前はフォルダの名前（ドライブの根なら経路）、場所は親のフォルダ、確定は経路の文字列
// （choose_folder_bookmark へ写す）。同じフォルダの別の綴りは最初の 1 つ。
void EditorController::append_folder_bookmark_choices(
    const FolderBookmarks &folders, std::vector<core::CommandChoice> &entries) const
{
    FolderBookmarks listed;
    for (const core::FilePath &folder : folders.folders)
    {
        if (bookmarks_contain(listed, folder))
        {
            continue;
        }
        entries.push_back(core::CommandChoice{core::tab_title_for(folder, core::SaveState::saved),
                                              std::string(folder.text()),
                                              core::CommandChoiceKind::land,
                                              core::tab_folder_for(folder),
                                              core::PaletteOrigin::folder_bookmark,
                                              std::nullopt,
                                              {}});
        listed.folders.push_back(folder);
    }
}

// フォルダを列の先頭に置く。`*` ではフォルダが先、files の検索ではフォルダが後ろになるのは
// listed_positions の出どころの段（ADR 0198 の 2026-12-02 の追補）。
std::vector<core::CommandChoice>
EditorController::palette_entries(const FileBookmarks &bookmarks,
                                  const FolderBookmarks &folders) const
{
    std::vector<core::CommandChoice> entries;
    append_folder_bookmark_choices(folders, entries);
    auto tabs = palette_tabs(bookmarks);
    entries.insert(entries.end(), std::make_move_iterator(tabs.begin()),
                   std::make_move_iterator(tabs.end()));
    append_bookmark_choices(bookmarks, entries);
    const auto history = ports_.history.read();
    if (!history)
    {
        return entries;
    }
    for (const core::FilePath &path : history.value().files)
    {
        if (!open_tab_of(path).has_value() && !bookmarks_contain(bookmarks, path, ports_.files))
        {
            entries.push_back(core::CommandChoice{core::tab_title_for(path, core::SaveState::saved),
                                                  std::string(path.text()),
                                                  core::CommandChoiceKind::open,
                                                  core::tab_folder_for(path),
                                                  core::PaletteOrigin::history,
                                                  std::nullopt,
                                                  {}});
        }
    }
    return entries;
}

// 名前は打ったまま（どの綴りでも検索の文字に当たる）、場所は解いた先のフォルダ、確定は解いた経路。
std::optional<core::CommandChoice> EditorController::new_file_choice(std::string_view typed) const
{
    const auto named = core::FilePath::parse(typed);
    auto label = core::DisplayText::parse(typed);
    if (!named.has_value() || !label.has_value())
    {
        return std::nullopt;
    }
    const auto target = ports_.files.resolve(named.value());
    if (!target || open_tab_of(target.value()).has_value() || !names_new_document(target.value()))
    {
        return std::nullopt;
    }
    const auto stamp = ports_.files.stamp(target.value());
    if (stamp.has_value() || stamp.error() != FileFailure::not_found)
    {
        return std::nullopt;
    }
    return core::CommandChoice{std::move(label).value(),
                               std::string(target.value().text()),
                               core::CommandChoiceKind::open,
                               core::tab_folder_for(target.value()),
                               core::PaletteOrigin::new_file,
                               std::nullopt,
                               {}};
}

namespace
{
// 面の行が指すブックマークの種類。まだ無いファイルの行（#2538）と、ファイルでもフォルダでもない行は
// 値が無い。
[[nodiscard]] std::optional<BookmarkPlace> bookmark_place_of(const core::CommandChoice &choice)
{
    if (choice.kind == core::CommandChoiceKind::open)
    {
        return choice.origin == std::optional{core::PaletteOrigin::new_file}
                   ? std::nullopt
                   : std::optional{BookmarkPlace::file};
    }
    const bool folder = choice.kind == core::CommandChoiceKind::land &&
                        choice.origin == std::optional{core::PaletteOrigin::folder_bookmark};
    return folder ? std::optional{BookmarkPlace::folder} : std::nullopt;
}
} // namespace

// 保存済みの文書か、面で選んだファイルかフォルダだけ。設定/Ex/検索の文字列をパスとして解釈
// しない。フォルダは `*` のフォルダの候補（ADR 0198 の決定 3）。
std::optional<BookmarkTarget> EditorController::bookmark_target() const
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        const auto &path = state_.document().path;
        return path.has_value() ? std::optional{BookmarkTarget{path.value(), BookmarkPlace::file}}
                                : std::nullopt;
    }
    const auto *palette = std::get_if<core::CommandPalette>(&input.value());
    if (palette == nullptr)
    {
        return std::nullopt;
    }
    const auto choice = palette->choice_at(palette->selected());
    if (!choice.has_value())
    {
        return std::nullopt;
    }
    const auto place = bookmark_place_of(choice.value());
    if (!place.has_value())
    {
        return std::nullopt;
    }
    const auto path = core::FilePath::parse(choice.value().command);
    if (!path.has_value())
    {
        return std::nullopt;
    }
    return BookmarkTarget{path.value(), place.value()};
}

bool EditorController::bookmark_toggle_allowed() const
{
    if (state_.composition().has_value() || (command_line_active() && !command_palette_active()))
    {
        return false;
    }
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return true;
    }
    const auto *palette = std::get_if<core::CommandPalette>(&input.value());
    // 設定のコマンド（:）と操作の一覧（?）の面にはファイルが無いので、何も出さず何もしない。
    // 全文検索（!）の当たりの行と診断（^）の行はブックマークの対象ではない（ADR 0167・設計席の決め
    // 2026-11-16・#1939）。参照（&）と記号（%）とクイックフィックス（=）の行も同じ（#1947・#1955・
    // #2005）。
    return palette != nullptr && palette->scope() != core::PaletteScope::commands &&
           palette->scope() != core::PaletteScope::operations &&
           palette->scope() != core::PaletteScope::project_hits &&
           palette->scope() != core::PaletteScope::diagnostics &&
           palette->scope() != core::PaletteScope::references &&
           palette->scope() != core::PaletteScope::symbols &&
           palette->scope() != core::PaletteScope::code_actions &&
           palette->scope() != core::PaletteScope::marks &&
           palette->scope() != core::PaletteScope::registers &&
           palette->scope() != core::PaletteScope::jumps &&
           palette->scope() != core::PaletteScope::changes &&
           palette->scope() != core::PaletteScope::messages;
}

void EditorController::accept(const ToggleBookmark &)
{
    // マークの一覧（`'`）の上ではブックマークではなく選んだマークを消す（#1932・ADR 0197 の決定
    // 4）。
    if (palette_scope_is(core::PaletteScope::marks))
    {
        delete_listed_mark();
        return;
    }
    if (!bookmark_toggle_allowed())
    {
        return;
    }
    const auto target = bookmark_target();
    if (!target.has_value())
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_bookmark_needs_saved_file));
        return;
    }
    switch (target.value().place)
    {
    case BookmarkPlace::file:
        toggle_file_bookmark(target.value().path);
        return;
    case BookmarkPlace::folder:
        toggle_folder_bookmark(target.value().path);
        return;
    }
}

// 操作の一覧から（面は閉じてから届く）。変換の間は何もしない（ToggleBookmark と同じ）。
void EditorController::accept(const ToggleRootBookmark &)
{
    if (state_.composition().has_value())
    {
        return;
    }
    const auto &root = state_.settings().root;
    if (!root.has_value())
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_root_bookmark_needs_root));
        return;
    }
    // 相対の root（`:set root=src`）は一覧の codec が書けないので、読み書きの前に断る（ADR 0198 の
    // 2026-12-02 の追補）。
    if (!core::rooted_path_text(root.value().text()))
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_root_bookmark_not_absolute,
                      {std::string(root.value().text())}));
        return;
    }
    toggle_folder_bookmark(root.value());
}

void EditorController::toggle_file_bookmark(const core::FilePath &path)
{
    const auto before = ports_.bookmarks.read();
    if (!before)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_bookmarks_unreadable));
        return;
    }
    const bool removing = bookmarks_contain(before.value(), path, ports_.files);
    const auto after = bookmarks_toggled(before.value(), path, ports_.files);
    if (!after)
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_bookmark_limit, {std::to_string(bookmark_limit)}));
        return;
    }
    if (!ports_.bookmarks.write(after.value()))
    {
        reject(ui_notice(core::UiMessage::notice_bookmarks_unsaved));
        return;
    }
    // 次に起動画面が出たら読み直す（ADR 0172 の追補 25）。
    mark_start_lists_stale();
    close_command_input();
    state_ =
        state_.with_command_message(ui_notice(removing ? core::UiMessage::notice_bookmark_removed
                                                       : core::UiMessage::notice_bookmark_added));
}

// ファイルと同じ「読む → 付け外し → 書く」（ほかの窓の分を失わない・読めなければ上書きしない）。
// 起動画面の一覧はフォルダを持たないので読み直しの印は立てない。
void EditorController::toggle_folder_bookmark(const core::FilePath &folder)
{
    const auto before = ports_.folder_bookmarks.read();
    if (!before)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_bookmarks_unreadable));
        return;
    }
    const bool removing = bookmarks_contain(before.value(), folder);
    const auto after = bookmarks_toggled(before.value(), folder);
    if (!after)
    {
        state_ = state_.with_command_message(
            ui_notice(core::UiMessage::notice_bookmark_limit, {std::to_string(bookmark_limit)}));
        return;
    }
    if (!ports_.folder_bookmarks.write(after.value()))
    {
        reject(ui_notice(core::UiMessage::notice_bookmarks_unsaved));
        return;
    }
    close_command_input();
    state_ = state_.with_command_message(
        ui_notice(removing ? core::UiMessage::notice_folder_bookmark_removed
                           : core::UiMessage::notice_folder_bookmark_added));
}

void EditorController::choose_folder_bookmark(const core::CommandChoice &choice)
{
    close_command_input();
    const auto folder = core::FilePath::parse(choice.command);
    if (!folder.has_value())
    {
        return;
    }
    if (!ports_.files.folder_exists(folder.value()))
    {
        state_ = state_.with_command_message(ui_notice(
            core::UiMessage::notice_folder_bookmark_missing, {std::string(folder.value().text())}));
        return;
    }
    set_explorer_root(folder.value());
}

void EditorController::accept(const ActivateCommandChoice &intent)
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return;
    }
    if (const auto *palette = std::get_if<core::CommandPalette>(&input.value()))
    {
        // クリックも Enter と同じ確定なので、あふれた面は同じ 1 か所で断る（#1568）。
        if (intent.index < palette->count() && !refused_overflow())
        {
            submit_palette(palette->selected_at(intent.index));
        }
    }
}

void EditorController::submit_palette(const core::CommandPalette &palette)
{
    const auto chosen = palette.choice_at(palette.selected());
    if (!chosen.has_value())
    {
        return;
    }
    const auto &choice = chosen.value();
    // 全文検索の当たりは、その行と桁へキャレットを置く開き方（ADR 0167 の決定 5）。
    if (choice.origin == core::PaletteOrigin::project_hit)
    {
        open_project_hit(palette.selected());
        return;
    }
    switch (choice.kind)
    {
    case core::CommandChoiceKind::execute:
        static_cast<void>(evaluate_command(choice.command));
        return;
    case core::CommandChoiceKind::open:
        // 入力を閉じてから開く（evaluate_command と同じ順・choice は入力ではなく手元の列を指す）。
        // open の候補は palette_entries が検証済みの FilePath の text() から作るので parse は必ず
        // 成功する（不変条件）。失敗したら何もしない。
        close_command_input();
        if (const auto path = core::FilePath::parse(choice.command); path.has_value())
        {
            open_listed(path.value(), choice.origin, OpenedAs::pinned);
        }
        return;
    case core::CommandChoiceKind::operate:
        // 面を閉じて頼まれた操作を 1 意図だけ立てる。実行は ui の run_operation で、controller は
        // 操作ごとの分岐を持たない（ADR 0078 の決定 7・8）。
        close_command_input();
        // Vim の NORMAL / VISUAL の切り取り・コピー・貼り付け・削除・すべて選択は、メニューと同じ
        // Vim の鍵の列の道（追補 #1051）。
        if (choice.operation.has_value())
        {
            run_listed_operation(choice.operation.value());
        }
        return;
    case core::CommandChoiceKind::land:
        // 参照（#1947）・記号（#1955）と診断（#1939）は出どころで分ける。
        land_palette_choice(choice);
        return;
    case core::CommandChoiceKind::fill:
        break;
    }
    auto next = palette.filled(choice.command);
    if (!next)
    {
        state_ = state_.with_command_message(core::ex_failure_message(next.error()));
        return;
    }
    state_ = state_.with_command_input(std::move(next).value());
    reach_font_families();
}

std::optional<CompositionView> EditorController::command_composed() const
{
    if (!command_line_active())
    {
        return std::nullopt;
    }
    return composition_view_of(state_.composition());
}
} // namespace nenenib::application
