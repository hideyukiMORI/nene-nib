#include "EditorState.hpp"

#include "FileFolder.hpp"
#include "FileIdentity.hpp"
#include "SaveState.hpp"
#include "SearchLine.hpp"
#include "TabTitle.hpp"
#include "VimMarkEdits.hpp"
#include "VimStep.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
// 新規の本文は空・無題・UTF-8 で、改行は CRLF（ADR 0009 の決定 8）。位置 0 が保存時点なので、
// 何も打たずに閉じるときは未保存にならない（ADR 0010 の決定 7）。
constexpr std::size_t first_line = 1;
constexpr std::size_t initial_visible_lines = 1;

// 起動のときの文書と NewTab の文書は同じ「空の無題」の 1 つ（ADR 0056 の決定 3・ARC-001）。
[[nodiscard]] DocumentState untitled_document(core::DisplayLanguage language)
{
    const Document document{std::nullopt, core::TextEncoding::utf8, std::size_t{0}};
    return DocumentState{
        core::TextBuffer::empty(),
        core::collapsed_at(core::Offset{0}),
        core::EditHistory::empty(),
        document,
        core::LineNumber{first_line},
        std::nullopt,
        std::nullopt,
        DocumentView{core::tab_title_for(std::nullopt, core::SaveState::saved, language),
                     std::nullopt, document.encoding, core::SaveState::saved, std::nullopt}};
}

[[nodiscard]] std::ptrdiff_t distance_of(std::size_t index) noexcept
{
    return static_cast<std::ptrdiff_t>(index);
}

// 脇のタブの 2 つの形（ADR 0059 の決定 4）。写し先が足りなければ std::visit が落ちる（CPP-002）。
[[nodiscard]] std::optional<std::shared_ptr<const DocumentState>>
loaded_of(const std::shared_ptr<const DocumentState> &tab)
{
    return tab;
}

[[nodiscard]] std::optional<std::shared_ptr<const DocumentState>>
loaded_of(const std::shared_ptr<const UnloadedDocument> &)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<std::shared_ptr<const DocumentState>>
loaded_bundle(const ParkedTab &tab)
{
    return std::visit([](const auto &value) { return loaded_of(value); }, tab);
}

[[nodiscard]] std::optional<UnloadedDocument>
unloaded_of(const std::shared_ptr<const DocumentState> &)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<UnloadedDocument>
unloaded_of(const std::shared_ptr<const UnloadedDocument> &tab)
{
    return *tab;
}
// 退避番号 id のタブの帯の位置。帯に無ければ値なし。
[[nodiscard]] std::optional<std::size_t> position_of(const std::vector<AutosaveId> &ids,
                                                     AutosaveId id)
{
    const auto found = std::ranges::find(ids, id);
    if (found == ids.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(ids.begin(), found));
}

// まだ動かしていない帯の位置のうち、順位がいちばん大きいもの。同じ順位なら帯の右のもの（帯の順で
// 左ほど最近になる）。まだ動かしていない位置が 1 つは残っているときだけ呼ぶ。
[[nodiscard]] std::size_t oldest_untouched(std::span<const std::size_t> ranks,
                                           const std::vector<bool> &touched)
{
    std::size_t oldest = ranks.size();
    for (std::size_t position = 0; position < ranks.size(); ++position)
    {
        if (!touched.at(position) && (oldest == ranks.size() || ranks[position] >= ranks[oldest]))
        {
            oldest = position;
        }
    }
    return oldest;
}

// 2 枠の向かいの側（枠を移ると操作中の枠の側が反転する・ADR 0148 の決定 2）。
[[nodiscard]] core::PaneSide opposite_side(core::PaneSide side) noexcept
{
    switch (side)
    {
    case core::PaneSide::first:
        return core::PaneSide::second;
    case core::PaneSide::second:
        return core::PaneSide::first;
    }
    std::unreachable();
}

// もう 1 つの枠の和型を読む 1 対（ADR 0155 の決定 1）。選択肢が増えたら std::visit が落ちる。
[[nodiscard]] const PaneView *pane_in(const PaneView &view) noexcept
{
    return &view;
}

[[nodiscard]] const PaneView *pane_in(const PreviewView &) noexcept
{
    return nullptr;
}

[[nodiscard]] const PreviewView *preview_in(const PaneView &) noexcept
{
    return nullptr;
}

[[nodiscard]] const PreviewView *preview_in(const PreviewView &view) noexcept
{
    return &view;
}

// 受け身の本文の枠なら、その表示。無い・プレビューなら nullptr。
[[nodiscard]] const PaneView *pane_of(const std::optional<OtherView> &other) noexcept
{
    if (!other.has_value())
    {
        return nullptr;
    }
    return std::visit([](const auto &view) { return pane_in(view); }, other.value());
}

// プレビューの枠なら、その値。無い・本文の枠なら nullptr。
[[nodiscard]] const PreviewView *preview_of(const std::optional<OtherView> &other) noexcept
{
    if (!other.has_value())
    {
        return nullptr;
    }
    return std::visit([](const auto &view) { return preview_in(view); }, other.value());
}

// path が from そのものか from の下なら、to の下の同じ所（#1014）。当たらなければ値なし。
[[nodiscard]] std::optional<core::FilePath> moved_path(const std::optional<core::FilePath> &path,
                                                       const core::FilePath &from,
                                                       const core::FilePath &to)
{
    if (!path.has_value() || !core::folder_contains(from, path.value()))
    {
        return std::nullopt;
    }
    const std::string_view rest = path.value().text().substr(core::folder_spelling(from).size());
    auto moved = core::FilePath::parse(std::string(to.text()) + std::string(rest));
    if (!moved)
    {
        return std::nullopt;
    }
    return std::move(moved).value();
}

// 名前を変えた文書の実体の名前（ADR 0056 の 2026-12-18 の追補・#2352）。実体の名前が変えた綴りの
// 下にあれば同じ規則で写し、無ければ値なしへ落とす（古い名前のまま残すと、その名前に後から出来た
// 別のファイルを同じと見てしまう。値なしは経路の文字列の比べだけになる安全な側）。
[[nodiscard]] std::optional<FileIdentity>
moved_identity(const std::optional<FileIdentity> &identity, const core::FilePath &from,
               const core::FilePath &to)
{
    if (!identity.has_value())
    {
        return std::nullopt;
    }
    auto moved = moved_path(identity.value().final_path, from, to);
    if (!moved.has_value())
    {
        return std::nullopt;
    }
    return FileIdentity{std::move(moved).value()};
}
} // namespace

EditorState::EditorState(core::Appearance appearance, core::EditMode mode, DocumentState untitled)
    : text_(std::move(untitled.text)), selection_(untitled.selection),
      history_(std::move(untitled.history)),
      scroll_(ScrollState{untitled.first_visible, initial_visible_lines}), appearance_(appearance),
      mode_(mode), vim_(core::vim_resting_state(
                       core::VimRegister{std::string{}, core::VimRegisterKind::uninitialized})),
      document_(std::move(untitled.document)), vim_marks_(untitled.marks),
      vim_eol_(untitled.vim_eol.value_or(vim_end_of_line_decided(text_, 0))),
      words_(untitled.words),
      settings_(std::make_shared<const core::EditorSettings>(core::default_editor_settings()))
{
    vim_which_wrap_flags_ = core::vim_which_wrap_of(settings_->whichwrap);
    vim_.clipboard_unnamed = settings_->clipboard_unnamed;
    refresh_vim_text(true);
}

const core::ThemeCatalog &EditorState::themes() const noexcept
{
    return themes_;
}

EditorState EditorState::with_themes(core::ThemeCatalog themes) const
{
    EditorState next = *this;
    next.themes_ = std::move(themes);
    return next;
}

EditorState EditorState::create(core::Appearance appearance, core::EditMode mode)
{
    // 引数なしで起動した Vim の無題と同じに、起動の無題は 1 行目の 1 項を持つ。新しいタブは
    // 持たない（Vim の `:tabnew` のバッファは自分の項を持たない・ADR 0152 の追補 #1124）。
    // 状態の表示言語の既定は日本語（合成ルートの解決は create の後に置き直す・題名は置くときに作り
    // 直す）。
    DocumentState untitled = untitled_document(core::DisplayLanguage::japanese);
    untitled.marks = core::vim_marks_opened(core::VimMarkPosition{core::LineNumber{first_line}, 0});
    return EditorState(appearance, mode, std::move(untitled));
}

const core::TextBuffer &EditorState::text() const noexcept
{
    return text_;
}

const core::TextBuffer &EditorState::vim_text() const noexcept
{
    return vim_text_ != nullptr ? *vim_text_ : text_;
}

core::VimEmptyText EditorState::vim_empty_text() const noexcept
{
    return vim_text_ != nullptr && vim_text_->size_bytes() == 0 ? core::VimEmptyText::one_line
                                                                : core::VimEmptyText::no_lines;
}

bool EditorState::vim_eol() const noexcept
{
    return vim_eol_.up;
}

bool EditorState::fit_tab_stop()
{
    const core::TabStop stop = vim_indent().tab_stop;
    if (text_.tab_stop() == stop)
    {
        return false;
    }
    text_ = text_.with_tab_stop(stop);
    return true;
}

DocumentState EditorState::fitted(DocumentState bundle) const
{
    const core::TabStop stop =
        core::indent_for(settings_->indent, bundle.document.indent_override).tab_stop;
    if (!(bundle.text.tab_stop() == stop))
    {
        bundle.text = bundle.text.with_tab_stop(stop);
    }
    return bundle;
}

void EditorState::refresh_vim_text(bool text_changed)
{
    text_changed = fit_tab_stop() || text_changed;
    const std::size_t cut =
        mode_ == core::EditMode::vim && vim_eol_.up ? text_.final_line_break_bytes() : 0;
    if (cut == 0)
    {
        vim_text_.reset();
        return;
    }
    if (!text_changed && vim_text_ != nullptr)
    {
        return;
    }
    const std::size_t size = text_.size_bytes();
    vim_text_ = std::make_shared<const core::TextBuffer>(
        text_.erase(core::Offset{size - cut}, core::Offset{size}));
}

const core::Selection &EditorState::selection() const noexcept
{
    return selection_;
}

const core::EditHistory &EditorState::history() const noexcept
{
    return history_;
}

const ScrollState &EditorState::scroll() const noexcept
{
    return scroll_;
}

core::CaretAffinity EditorState::caret_affinity() const noexcept
{
    return caret_affinity_;
}

EditorState EditorState::with_caret_affinity(core::CaretAffinity affinity) const &
{
    return EditorState(*this).with_caret_affinity(affinity);
}

EditorState EditorState::with_caret_affinity(core::CaretAffinity affinity) &&
{
    caret_affinity_ = affinity;
    return std::move(*this);
}

core::LineEnding EditorState::line_ending() const noexcept
{
    return text_.line_ending();
}

core::Appearance EditorState::appearance() const noexcept
{
    return appearance_;
}

core::EditMode EditorState::mode() const noexcept
{
    return mode_;
}

const core::VimState &EditorState::vim() const noexcept
{
    return vim_;
}

const Document &EditorState::document() const noexcept
{
    return document_;
}

const std::optional<core::Composition> &EditorState::composition() const noexcept
{
    return composition_;
}

std::optional<FileFailure> EditorState::last_failure() const noexcept
{
    return last_failure_;
}

EditorState EditorState::with_appearance(core::Appearance appearance) const
{
    EditorState next(*this);
    next.appearance_ = appearance;
    return next;
}

const core::EditorSettings &EditorState::settings() const noexcept
{
    return *settings_;
}

std::optional<SettingsIssue> EditorState::settings_failure() const noexcept
{
    return settings_failure_;
}

EditorState EditorState::with_settings(core::EditorSettings settings) const
{
    EditorState next(*this);
    // 直前の検索は今の `ignorecase` `smartcase` で解き直す（`/abc` の後の `:set ic` で `n` が
    // 大小を畳む・Vim 9.1 の実測・#1041）。旗が変わったときだけ、ここ 1 か所で。
    const core::VimPatternCase letter_case = core::search_case(settings);
    if (letter_case != core::search_case(*settings_) && next.vim_.last_search.has_value())
    {
        next.vim_.last_search = next.vim_.last_search.value().recased(letter_case);
    }
    // 設定から写す engine の入力（'whichwrap' の旗・無名と OS の同期）はここと構築の 2 か所だけで
    // 置く（ADR 0196 と ADR 0051 の 2026-12-09 の追補）。engine は読むだけ。
    next.vim_which_wrap_flags_ = core::vim_which_wrap_of(settings.whichwrap);
    next.vim_.clipboard_unnamed = settings.clipboard_unnamed;
    const bool restopped = !(settings.indent.tab_stop == settings_->indent.tab_stop);
    next.settings_ = std::make_shared<const core::EditorSettings>(std::move(settings));
    next.refresh_vim_text(false);
    if (restopped)
    {
        next.refit_parked();
    }
    return next;
}

void EditorState::refit_parked()
{
    for (ParkedTab &tab : parked_)
    {
        const auto bundle = loaded_bundle(tab);
        if (!bundle.has_value())
        {
            continue;
        }
        const core::TabStop stop =
            core::indent_for(settings_->indent, bundle.value()->document.indent_override).tab_stop;
        if (!(bundle.value()->text.tab_stop() == stop))
        {
            tab = std::make_shared<const DocumentState>(fitted(*bundle.value()));
        }
    }
}

EditorState EditorState::with_settings_failure(std::optional<SettingsIssue> failure) const
{
    EditorState next(*this);
    next.settings_failure_ = failure;
    return next;
}

EditorState EditorState::with_mode(core::EditMode mode) const
{
    EditorState next(*this);
    // 通常モードから Vim のモードへ入るときにアクティブの文書の旗を決め直す（ADR 0188 の決定 1）。
    // 置いた束は入った回数が違うので、広げるときに決め直す（spread）。
    if (mode_ != core::EditMode::vim && mode == core::EditMode::vim)
    {
        ++next.vim_entries_;
        next.vim_eol_ = vim_end_of_line_decided(text_, next.vim_entries_);
    }
    next.mode_ = mode;
    next.refresh_vim_text(false);
    return next;
}

core::DisplayLanguage EditorState::display_language() const noexcept
{
    return display_language_;
}

EditorState EditorState::with_display_language(core::DisplayLanguage language) const
{
    EditorState next(*this);
    next.display_language_ = language;
    return next;
}

core::VimIndent EditorState::vim_indent() const noexcept
{
    return core::indent_for(settings_->indent, document_.indent_override);
}

EditorState EditorState::with_indent_override(core::IndentOverride local) const
{
    EditorState next(*this);
    next.document_.indent_override = local;
    next.refresh_vim_text(false);
    return next;
}

const std::string &EditorState::vim_whichwrap() const noexcept
{
    return settings_->whichwrap;
}

core::VimWhichWrap EditorState::vim_which_wrap_flags() const noexcept
{
    return vim_which_wrap_flags_;
}

const std::optional<CommandInput> &EditorState::command_input() const noexcept
{
    return command_input_;
}

const std::optional<core::DisplayText> &EditorState::command_message() const noexcept
{
    return command_message_;
}

EditorState EditorState::with_command_input(std::optional<CommandInput> command) const
{
    EditorState next(*this);
    // preview は検索の入力行が開いているあいだだけある（ADR 0041 の決定 2）。どの経路で入力行が
    // 閉じても（Enter・Esc・モードの切替・Ex への置き換え）ここで一緒に消える。
    if (!command.has_value() || !std::holds_alternative<core::SearchLine>(command.value()))
    {
        next.search_preview_ = std::nullopt;
    }
    // VISUAL から開いた印は、同じ Ex の入力行が書き換わる間だけ残る（#1572）。閉じる（Enter・Esc・
    // Ctrl+C・空の行の Backspace・クリック・タブの切り替え・通常 / Vim の切り替え）か別の面に
    // 置き換わると、ここで倒れる。
    const auto is_ex = [](const std::optional<CommandInput> &input)
    { return input.has_value() && std::holds_alternative<core::CommandLine>(input.value()); };
    next.visual_command_line_ = visual_command_line_ && is_ex(command_input_) && is_ex(command);
    // `Ctrl-R` の待ちは同じ種類の入力行が書き換わる間だけ残る（#2192）。
    next.command_register_wait_ = command_register_wait_ && command_input_.has_value() &&
                                  command.has_value() &&
                                  command_input_.value().index() == command.value().index();
    next.command_input_ = std::move(command);
    return next;
}

bool EditorState::visual_command_line() const noexcept
{
    return visual_command_line_;
}

EditorState EditorState::with_visual_command_line(bool from_visual) const
{
    EditorState next(*this);
    const bool ex = command_input_.has_value() &&
                    std::holds_alternative<core::CommandLine>(command_input_.value());
    next.visual_command_line_ = from_visual && ex;
    return next;
}

bool EditorState::command_register_wait() const noexcept
{
    return command_register_wait_;
}

EditorState EditorState::with_command_register_wait(bool waiting) const
{
    EditorState next(*this);
    next.command_register_wait_ = waiting && command_input_.has_value();
    return next;
}

const std::optional<SearchPreview> &EditorState::search_preview() const noexcept
{
    return search_preview_;
}

EditorState EditorState::with_search_preview(std::optional<SearchPreview> preview) const
{
    EditorState next(*this);
    next.search_preview_ = preview;
    return next;
}

const core::InputHistory &EditorState::ex_history() const noexcept
{
    return ex_history_;
}

const core::InputHistory &EditorState::search_history() const noexcept
{
    return search_history_;
}

EditorState EditorState::with_ex_history(core::InputHistory history) const
{
    EditorState next(*this);
    next.ex_history_ = std::move(history);
    return next;
}

EditorState EditorState::with_search_history(core::InputHistory history) const
{
    EditorState next(*this);
    next.search_history_ = std::move(history);
    return next;
}

const ExplorerState &EditorState::explorer() const noexcept
{
    return *explorer_;
}

EditorState EditorState::with_explorer(ExplorerState explorer) const
{
    EditorState next(*this);
    next.explorer_ = std::make_shared<const ExplorerState>(std::move(explorer));
    return next;
}

const FindState &EditorState::find() const noexcept
{
    return *find_;
}

EditorState EditorState::with_find(FindState find) const
{
    EditorState next(*this);
    next.find_ = std::make_shared<const FindState>(std::move(find));
    return next;
}

const std::vector<core::VimKey> &EditorState::key_map_pending() const noexcept
{
    return key_map_pending_;
}

EditorState EditorState::with_key_map_pending(std::vector<core::VimKey> pending) const
{
    EditorState next(*this);
    next.key_map_pending_ = std::move(pending);
    return next;
}

EditorState EditorState::with_command_message(std::optional<core::DisplayText> message) const
{
    EditorState next(*this);
    next.command_message_ = std::move(message);
    return next;
}

const std::vector<DocumentReading> &EditorState::readings() const noexcept
{
    return readings_;
}

EditorState EditorState::with_readings(std::vector<DocumentReading> readings) const
{
    EditorState next(*this);
    next.readings_ = std::move(readings);
    return next;
}

EditorState EditorState::with_vim(core::VimState vim) const &
{
    return EditorState(*this).with_vim(std::move(vim));
}

EditorState EditorState::with_vim(core::VimState vim) &&
{
    vim_ = std::move(vim);
    return std::move(*this);
}

EditorState EditorState::with_selection(core::Selection selection) const &
{
    return EditorState(*this).with_selection(selection);
}

EditorState EditorState::with_selection(core::Selection selection) &&
{
    selection_ = selection;
    caret_affinity_ = core::CaretAffinity::leading;
    return std::move(*this);
}

EditorState EditorState::with_scroll(ScrollState scroll) const &
{
    return EditorState(*this).with_scroll(scroll);
}

EditorState EditorState::with_scroll(ScrollState scroll) &&
{
    scroll_ = scroll;
    return std::move(*this);
}

EditorState EditorState::with_edit(core::TextBuffer text, core::Selection selection,
                                   core::EditHistory history, Document document) const &
{
    return EditorState(*this).with_edit(std::move(text), selection, std::move(history),
                                        std::move(document));
}

EditorState EditorState::with_edit(core::TextBuffer text, core::Selection selection,
                                   core::EditHistory history, Document document) &&
{
    text_ = std::move(text);
    selection_ = selection;
    caret_affinity_ = core::CaretAffinity::leading;
    history_ = std::move(history);
    document_ = std::move(document);
    refresh_vim_text(true);
    return std::move(*this);
}

EditorState EditorState::with_words_edited(const core::Edit &edit) const &
{
    return EditorState(*this).with_words_edited(edit);
}

EditorState EditorState::with_words_edited(const core::Edit &edit) &&
{
    if (!words_.has_value())
    {
        return std::move(*this);
    }
    // 大きな編集（消える＋入るが 64 KiB 超）と、上限を超える本文は表を捨てる（設計席の追補
    // 2026-11-18）。次に補完を使ったときに with_word_table が作り直す。
    const std::size_t touched = edit.removed.size() + edit.inserted.size();
    const std::size_t after = text_.size_bytes() - edit.removed.size() + edit.inserted.size();
    if (touched > core::word_table_edit_limit || after > core::word_table_byte_limit)
    {
        words_.reset();
        return std::move(*this);
    }
    words_ = words_.value().edited(text_, edit);
    return std::move(*this);
}

EditorState EditorState::with_word_table() const
{
    EditorState next(*this);
    if (!next.words_.has_value())
    {
        next.words_ = core::WordTable::of(text_);
    }
    return next;
}

const std::optional<core::WordTable> &EditorState::word_table() const noexcept
{
    return words_;
}

std::vector<const core::WordTable *> EditorState::parked_word_tables() const
{
    std::vector<const core::WordTable *> tables;
    for (std::size_t position = 0; position < tab_count(); ++position)
    {
        const DocumentState *bundle = parked_bundle_at(position);
        if (bundle != nullptr && bundle->words.has_value())
        {
            tables.push_back(&bundle->words.value());
        }
    }
    return tables;
}

EditorState EditorState::with_history(core::EditHistory history) const &
{
    return EditorState(*this).with_history(std::move(history));
}

EditorState EditorState::with_history(core::EditHistory history) &&
{
    history_ = std::move(history);
    refresh_vim_text(false);
    return std::move(*this);
}

EditorState EditorState::with_document(Document document) const &
{
    return EditorState(*this).with_document(std::move(document));
}

EditorState EditorState::with_document(Document document) &&
{
    // 名前が変わる保存は言語をパスから引き直す。同じパスのままなら `:set filetype=` の上書きを
    // 保つ（ADR 0154 の決定 5）。
    if (document.path != document_.path)
    {
        language_ = language_of(document);
    }
    document_ = std::move(document);
    refresh_vim_text(false);
    return std::move(*this);
}

EditorState EditorState::with_intent_cleared() const
{
    EditorState next(*this);
    next.last_failure_ = std::nullopt;
    next.closing_ = false;
    next.close_request_ = std::nullopt;
    next.operation_request_ = std::nullopt;
    next.tab_sweep_request_ = std::nullopt;
    next.window_quit_ = std::nullopt;
    next.display_question_ = false;
    next.outside_question_ = std::nullopt;
    return next;
}

EditorState EditorState::with_composition(std::optional<core::Composition> composition) const
{
    EditorState next(*this);
    next.composition_ = std::move(composition);
    return next;
}

EditorState EditorState::with_failure(std::optional<FileFailure> failure) const
{
    EditorState next(*this);
    next.last_failure_ = failure;
    return next;
}

EditorState EditorState::with_opened(core::TextBuffer text, Document document) const
{
    EditorState next(*this);
    next.text_ = std::move(text);
    next.selection_ = core::collapsed_at(core::Offset{0});
    next.caret_affinity_ = core::CaretAffinity::leading;
    next.history_ = core::EditHistory::empty();
    next.scroll_ = ScrollState{core::LineNumber{first_line}, scroll_.visible_lines};
    next.document_ = std::move(document);
    next.display_ = core::DisplayForm::text;
    next.language_ = language_of(next.document_);
    next.syntax_enabled_ = true;
    next.diagnostics_.reset();
    next.diagnostics_version_ = 0;
    next.diagnostics_count_ = core::DiagnosticsCount::complete;
    next.diagnostics_origin_ = DiagnosticsOrigin::language_server;
    next.display_inquiry_ = DisplayInquiry::unjudged;
    next.inquiry_cause_ = DisplayInquiryCause::opening;
    // 本文が丸ごと替わるので、同じ文書を見るもう 1 つの枠は先頭に戻す（ADR 0148 の決定 5）。
    next.restart_other_showing(autosave_ids_.at(active_));
    // 開いた位置（1 行目）をジャンプの列に 1 項持って始める（ADR 0152 の追補 #1116）。
    next.vim_marks_ =
        core::vim_marks_opened(core::VimMarkPosition{core::LineNumber{first_line}, 0});
    // 開いたときに旗を決める（ADR 0188 の決定 1）。
    next.vim_eol_ = vim_end_of_line_decided(next.text_, vim_entries_);
    // 語の表は開く道で作らない（最初に補完を使ったときに作る・設計席の追補 2026-11-18）。
    next.words_.reset();
    // 表の横の送りは前の本文の表のもの（#1883）。
    next.table_scrolls_ = PreviewTableScrolls{};
    next.table_grip_.reset();
    next.table_hovered_.reset();
    next.refresh_vim_text(true);
    return next;
}

core::DisplayForm EditorState::display() const noexcept
{
    return display_;
}

EditorState EditorState::with_display(core::DisplayForm display) const
{
    EditorState next(*this);
    next.display_ = display;
    return next;
}

core::Language EditorState::language() const noexcept
{
    return language_;
}

EditorState EditorState::with_language(core::Language language) const
{
    EditorState next(*this);
    next.language_ = language;
    return next;
}

bool EditorState::syntax_enabled() const noexcept
{
    return syntax_enabled_;
}

EditorState EditorState::with_syntax_enabled(bool enabled) const
{
    EditorState next(*this);
    next.syntax_enabled_ = enabled;
    return next;
}

const core::VimMarks &EditorState::vim_marks() const noexcept
{
    return vim_marks_;
}

EditorState EditorState::with_vim_marks(core::VimMarks marks) const &
{
    return EditorState(*this).with_vim_marks(std::move(marks));
}

EditorState EditorState::with_vim_marks(core::VimMarks marks) &&
{
    vim_marks_ = std::move(marks);
    return std::move(*this);
}

std::span<const core::Diagnostic> EditorState::diagnostics() const noexcept
{
    return diagnostics_of(diagnostics_);
}

std::uint64_t EditorState::diagnostics_version() const noexcept
{
    return diagnostics_version_;
}

core::DiagnosticsCount EditorState::diagnostics_count() const noexcept
{
    return diagnostics_count_;
}

DiagnosticsOrigin EditorState::diagnostics_origin() const noexcept
{
    return diagnostics_origin_;
}

EditorState EditorState::with_diagnostics(std::vector<core::Diagnostic> diagnostics,
                                          std::uint64_t version, core::DiagnosticsCount count,
                                          DiagnosticsOrigin origin) const
{
    EditorState next(*this);
    next.diagnostics_ = shared_diagnostics(std::move(diagnostics));
    next.diagnostics_version_ = version;
    next.diagnostics_count_ = count;
    next.diagnostics_origin_ = origin;
    return next;
}

EditorState EditorState::with_parked_diagnostics(std::size_t position,
                                                 std::vector<core::Diagnostic> diagnostics,
                                                 std::uint64_t version,
                                                 core::DiagnosticsCount count) const
{
    const auto loaded =
        position == active_ || position >= tab_count() ? std::nullopt : loaded_at(position);
    if (!loaded.has_value() || loaded.value()->diagnostics_origin == DiagnosticsOrigin::nibrc)
    {
        return *this;
    }
    auto bundle = *loaded.value();
    bundle.diagnostics = shared_diagnostics(std::move(diagnostics));
    bundle.diagnostics_version = version;
    bundle.diagnostics_count = count;
    EditorState next(*this);
    next.parked_.at(parked_index_of(position)) =
        std::make_shared<const DocumentState>(std::move(bundle));
    return next;
}

EditorState EditorState::with_parked_disk(std::size_t position, std::optional<FileStamp> stamp,
                                          DiskState disk) const
{
    const auto loaded =
        position == active_ || position >= tab_count() ? std::nullopt : loaded_at(position);
    if (!loaded.has_value())
    {
        return *this;
    }
    auto bundle = *loaded.value();
    bundle.document.stamp = stamp;
    bundle.document.disk = disk;
    EditorState next(*this);
    next.parked_.at(parked_index_of(position)) =
        std::make_shared<const DocumentState>(std::move(bundle));
    return next;
}

EditorState EditorState::with_parked_saved(std::size_t position, Document saved) const
{
    const auto loaded =
        position == active_ || position >= tab_count() ? std::nullopt : loaded_at(position);
    if (!loaded.has_value())
    {
        return *this;
    }
    auto bundle = *loaded.value();
    const auto save_state = save_state_of(saved, bundle.history.content_position());
    bundle.view = DocumentView{core::tab_title_for(saved.path, save_state, display_language_),
                               saved.path, saved.encoding, save_state, std::nullopt};
    bundle.document = std::move(saved);
    bundle = fitted(std::move(bundle));
    EditorState next(*this);
    next.parked_.at(parked_index_of(position)) =
        std::make_shared<const DocumentState>(std::move(bundle));
    return next;
}

DisplayInquiry EditorState::display_inquiry() const noexcept
{
    return display_inquiry_;
}

EditorState EditorState::with_display_inquiry(DisplayInquiry inquiry) const
{
    EditorState next(*this);
    next.display_inquiry_ = inquiry;
    if (!display_pending(inquiry))
    {
        next.inquiry_cause_ = DisplayInquiryCause::opening;
    }
    return next;
}

DisplayInquiryCause EditorState::display_inquiry_cause() const noexcept
{
    return inquiry_cause_;
}

EditorState EditorState::with_display_inquiry_cause(DisplayInquiryCause cause) const
{
    EditorState next(*this);
    next.inquiry_cause_ = cause;
    return next;
}

EditorState EditorState::with_virtual_columns() const
{
    EditorState next(*this);
    next.text_ = text_.with_virtual_columns();
    next.refresh_vim_text(true);
    return next;
}

bool EditorState::display_question() const noexcept
{
    return display_question_;
}

EditorState EditorState::with_display_question(bool question) const
{
    EditorState next(*this);
    next.display_question_ = question;
    return next;
}

const std::optional<OutsideQuestion> &EditorState::outside_question() const noexcept
{
    return outside_question_;
}

EditorState EditorState::with_outside_question(std::optional<OutsideQuestion> question) const
{
    EditorState next(*this);
    next.outside_question_ = std::move(question);
    return next;
}

EditorState EditorState::with_vim_end_of_line_redecided() const
{
    EditorState next(*this);
    next.vim_eol_ = vim_end_of_line_decided(text_, vim_entries_);
    next.refresh_vim_text(true);
    return next;
}

std::size_t EditorState::tab_count() const noexcept
{
    return parked_.size() + 1;
}

std::size_t EditorState::active_tab() const noexcept
{
    return active_;
}

const std::vector<ParkedTab> &EditorState::parked() const noexcept
{
    return parked_;
}

const std::vector<AutosaveId> &EditorState::autosave_ids() const noexcept
{
    return autosave_ids_;
}

std::uint64_t EditorState::tab_switches() const noexcept
{
    return tab_switches_;
}

std::size_t EditorState::parked_index_of(std::size_t position) const noexcept
{
    // 脇の列は帯の位置からアクティブを抜いた順なので、アクティブより右は 1 つずれる。
    return position < active_ ? position : position - 1;
}

std::optional<std::shared_ptr<const DocumentState>>
EditorState::loaded_at(std::size_t position) const
{
    return loaded_bundle(parked_.at(parked_index_of(position)));
}

const DocumentState *EditorState::parked_bundle_at(std::size_t position) const
{
    if (position >= tab_count() || position == active_)
    {
        return nullptr;
    }
    const auto loaded = loaded_at(position);
    return loaded.has_value() ? loaded.value().get() : nullptr;
}

std::optional<UnloadedDocument> EditorState::unloaded_at(std::size_t position) const
{
    if (position >= tab_count() || position == active_)
    {
        return std::nullopt;
    }
    return std::visit([](const auto &tab) { return unloaded_of(tab); },
                      parked_.at(parked_index_of(position)));
}

EditorState EditorState::with_restored(std::vector<UnloadedDocument> documents) const
{
    EditorState next(*this);
    for (UnloadedDocument &document : documents)
    {
        next.recency_ = core::tab_recency_opened(next.recency_, next.tab_count());
        next.parked_.emplace_back(std::make_shared<const UnloadedDocument>(std::move(document)));
        next.autosave_ids_.push_back(AutosaveId{next.next_autosave_id_++});
    }
    next.recency_ = core::tab_recency_touched(next.recency_, active_);
    return next;
}

EditorState EditorState::with_appended(std::vector<DocumentState> documents) const
{
    EditorState next(*this);
    for (DocumentState &document : documents)
    {
        next.recency_ = core::tab_recency_opened(next.recency_, next.tab_count());
        next.parked_.emplace_back(
            std::make_shared<const DocumentState>(fitted(std::move(document))));
        next.autosave_ids_.push_back(AutosaveId{next.next_autosave_id_++});
    }
    next.recency_ = core::tab_recency_touched(next.recency_, active_);
    return next;
}

EditorState EditorState::with_loaded(std::size_t position, DocumentState bundle) const
{
    if (!unloaded_at(position).has_value())
    {
        return *this;
    }
    EditorState next(*this);
    next.parked_.at(parked_index_of(position)) =
        std::make_shared<const DocumentState>(fitted(std::move(bundle)));
    return next;
}

EditorState EditorState::with_dropped(std::size_t position) const
{
    if (!unloaded_at(position).has_value())
    {
        return *this;
    }
    EditorState next(*this);
    next.parked_.erase(std::next(next.parked_.begin(), distance_of(parked_index_of(position))));
    next.autosave_ids_.erase(std::next(next.autosave_ids_.begin(), distance_of(position)));
    next.recency_ = core::tab_recency_closed(recency_, position);
    next.active_ = position < active_ ? active_ - 1 : active_;
    return next;
}

EditorState EditorState::with_recency_ranked(std::span<const std::size_t> ranks) const
{
    if (ranks.size() != tab_count())
    {
        return *this;
    }
    // いちばん古いものから先頭へ動かしていくと、最後に動かした順位 0 が先頭になる。起動の 1
    // 回だけで 本数は一覧の上限（256）までなので、毎回まだ動かしていない中から探す。
    EditorState next(*this);
    std::vector<bool> touched(ranks.size(), false);
    for (std::size_t round = 0; round < ranks.size(); ++round)
    {
        const std::size_t oldest = oldest_untouched(ranks, touched);
        touched.at(oldest) = true;
        next.recency_ = core::tab_recency_touched(next.recency_, oldest);
    }
    return next;
}

bool EditorState::closing() const noexcept
{
    return closing_;
}

EditorState EditorState::with_closing(bool closing) const
{
    EditorState next(*this);
    next.closing_ = closing;
    return next;
}

const std::optional<std::size_t> &EditorState::close_request() const noexcept
{
    return close_request_;
}

EditorState EditorState::with_close_request(std::optional<std::size_t> position) const
{
    EditorState next(*this);
    next.close_request_ = position;
    return next;
}

const std::optional<core::EditorOperation> &EditorState::operation_request() const noexcept
{
    return operation_request_;
}

EditorState
EditorState::with_operation_request(std::optional<core::EditorOperation> operation) const
{
    EditorState next(*this);
    next.operation_request_ = operation;
    return next;
}

const std::optional<TabSweep> &EditorState::tab_sweep_request() const noexcept
{
    return tab_sweep_request_;
}

EditorState EditorState::with_tab_sweep_request(std::optional<TabSweep> sweep) const
{
    EditorState next(*this);
    next.tab_sweep_request_ = sweep;
    return next;
}

const std::optional<WindowQuit> &EditorState::window_quit() const noexcept
{
    return window_quit_;
}

EditorState EditorState::with_window_quit(std::optional<WindowQuit> quit) const
{
    EditorState next(*this);
    next.window_quit_ = quit;
    return next;
}

std::int32_t EditorState::title_bar_width() const noexcept
{
    return title_bar_width_;
}

std::int32_t EditorState::tab_scroll() const noexcept
{
    return tab_scroll_;
}

const std::optional<core::TitleBarTarget> &EditorState::hovered() const noexcept
{
    return hovered_;
}

EditorState EditorState::with_title_bar_width(std::int32_t dip) const
{
    EditorState next(*this);
    next.title_bar_width_ = dip;
    return next;
}

EditorState EditorState::with_tab_scroll(std::int32_t dip) const
{
    EditorState next(*this);
    next.tab_scroll_ = dip;
    return next;
}

EditorState EditorState::with_hovered(std::optional<core::TitleBarTarget> hovered) const
{
    EditorState next(*this);
    next.hovered_ = hovered;
    return next;
}

TabTipPhase EditorState::tab_tip() const noexcept
{
    return tab_tip_;
}

EditorState EditorState::with_tab_tip(TabTipPhase phase) const
{
    EditorState next(*this);
    next.tab_tip_ = phase;
    return next;
}

const LanguageAnswers &EditorState::language_answers() const noexcept
{
    return language_answers_;
}

EditorState EditorState::with_language_answers(LanguageAnswers answers) const
{
    EditorState next(*this);
    next.language_answers_ = std::move(answers);
    return next;
}

const std::optional<LinkCardView> &EditorState::link_card() const noexcept
{
    return link_card_;
}

EditorState EditorState::with_link_card(std::optional<LinkCardView> card) const
{
    EditorState next(*this);
    next.link_card_ = std::move(card);
    return next;
}

const PreviewTableScrolls &EditorState::table_scrolls() const noexcept
{
    return table_scrolls_;
}

EditorState EditorState::with_table_scrolls(PreviewTableScrolls scrolls) const
{
    EditorState next(*this);
    next.table_scrolls_ = std::move(scrolls);
    return next;
}

const std::optional<PreviewTableGrip> &EditorState::table_grip() const noexcept
{
    return table_grip_;
}

EditorState EditorState::with_table_grip(std::optional<PreviewTableGrip> grip) const
{
    EditorState next(*this);
    next.table_grip_ = grip;
    return next;
}

std::optional<std::size_t> EditorState::table_hovered() const noexcept
{
    return table_hovered_;
}

EditorState EditorState::with_table_hovered(std::optional<std::size_t> table) const
{
    EditorState next(*this);
    next.table_hovered_ = table;
    return next;
}

// 置く（ADR 0056 の決定 1・4）。出ていく文書の選択はキャレットへ畳み（VISUAL を持ち越さない）、
// undo の単位を閉じる。題名は置くこの 1 回だけ作り、frame は並べるだけにする。
std::shared_ptr<const DocumentState> EditorState::parked_active() const
{
    auto history = history_.sealed();
    const auto save_state = save_state_of(document_, history.content_position());
    DocumentView view{core::tab_title_for(document_.path, save_state, display_language_),
                      document_.path, document_.encoding, save_state, std::nullopt};
    return std::make_shared<const DocumentState>(DocumentState{text_,
                                                               core::collapsed_at(selection_.caret),
                                                               std::move(history),
                                                               document_,
                                                               scroll_.first_visible,
                                                               vim_.wanted_column,
                                                               vim_.scroll_lines,
                                                               std::move(view),
                                                               scroll_.first_row,
                                                               scroll_.horizontal,
                                                               caret_affinity_,
                                                               display_,
                                                               display_inquiry_,
                                                               vim_marks_,
                                                               language_,
                                                               syntax_enabled_,
                                                               diagnostics_,
                                                               diagnostics_version_,
                                                               diagnostics_count_,
                                                               diagnostics_origin_,
                                                               vim_eol_,
                                                               words_,
                                                               table_scrolls_,
                                                               inquiry_cause_});
}

// 広げる（決定 1・4）。見えている行数は窓全体の値なので保ち、先頭行だけを文書から取る。
// Vim の文書ごとの値（欲しい列と 'scroll'）は engine の純関数が入れ替える。
void EditorState::spread(const DocumentState &tab)
{
    text_ = tab.text;
    selection_ = tab.selection;
    history_ = tab.history.sealed();
    document_ = tab.document;
    scroll_ = ScrollState{tab.first_visible, scroll_.visible_lines, tab.first_row, tab.horizontal};
    caret_affinity_ = tab.affinity;
    display_ = tab.display;
    display_inquiry_ = tab.inquiry;
    inquiry_cause_ = tab.inquiry_cause;
    vim_marks_ = tab.marks;
    language_ = tab.language;
    syntax_enabled_ = tab.syntax_enabled;
    diagnostics_ = tab.diagnostics;
    diagnostics_version_ = tab.diagnostics_version;
    diagnostics_count_ = tab.diagnostics_count;
    diagnostics_origin_ = tab.diagnostics_origin;
    vim_ = core::vim_switched_document(vim_, tab.wanted_column, tab.scroll_lines);
    // まだ決めていない束（読んだ文書）と、決めた後に通常モードを通った束はここで本文から決める
    // （ADR 0188 の決定 1）。Vim のモードのままのタブの切り替えでは置いた値を戻すだけ。
    vim_eol_ = tab.vim_eol.has_value() && tab.vim_eol.value().entry == vim_entries_
                   ? tab.vim_eol.value()
                   : vim_end_of_line_decided(text_, vim_entries_);
    words_ = tab.words;
    table_scrolls_ = tab.table_scrolls;
    // つかみと載せた棒は前のタブの表を指すので、タブの切り替えの 1 か所で捨てる（#1884 の L4）。
    table_grip_.reset();
    table_hovered_.reset();
    refresh_vim_text(true);
}

EditorState EditorState::switched_to(std::size_t position, const DocumentState &target) const
{
    EditorState next(*this);
    // 今の文書を元の位置に置くと、脇の束の添字が帯の位置と一致する。
    next.parked_.insert(std::next(next.parked_.begin(), distance_of(active_)), parked_active());
    next.parked_.erase(std::next(next.parked_.begin(), distance_of(position)));
    next.active_ = position;
    next.spread(target);
    ++next.tab_switches_;
    return next;
}

void EditorState::touch_active()
{
    recency_ = core::tab_recency_touched(recency_, active_);
    tab_walk_ = false;
}

EditorState EditorState::with_switched(std::size_t position) const
{
    if (position >= tab_count())
    {
        return *this;
    }
    // 歩きの途中でアクティブ自身を指されたら、着いた所で歩きを終える（ADR 0058 の決定 2）。
    if (position == active_)
    {
        EditorState next = with_walk_settled();
        next.touch_active();
        return next;
    }
    // まだ読んでいない文書へは切り替えない（読むのは controller・ADR 0059 の決定 5）。
    const auto target = loaded_at(position);
    if (!target.has_value())
    {
        return *this;
    }
    EditorState next = switched_to(position, *target.value());
    next.touch_active();
    return next;
}

EditorState EditorState::with_walked(std::size_t position) const
{
    if (position >= tab_count())
    {
        return *this;
    }
    if (position == active_)
    {
        EditorState next(*this);
        next.tab_walk_ = true;
        return next;
    }
    const auto target = loaded_at(position);
    if (!target.has_value())
    {
        return *this;
    }
    EditorState next = switched_to(position, *target.value());
    next.tab_walk_ = true;
    return next;
}

EditorState EditorState::with_walk_settled() const
{
    if (!tab_walk_)
    {
        return *this;
    }
    EditorState next(*this);
    next.touch_active();
    return next;
}

// ---------------------------------------------------------------- プレビューのタブ（ADR 0179）

const std::optional<AutosaveId> &EditorState::transient() const noexcept
{
    return transient_;
}

std::optional<std::size_t> EditorState::transient_tab() const
{
    if (!transient_.has_value())
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find(autosave_ids_, transient_.value());
    if (found == autosave_ids_.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(autosave_ids_.begin(), found));
}

EditorState EditorState::with_active_transient() const
{
    EditorState next(*this);
    next.transient_ = autosave_ids_.at(active_);
    return next;
}

EditorState EditorState::without_transient() const
{
    if (!transient_.has_value())
    {
        return *this;
    }
    EditorState next(*this);
    next.transient_.reset();
    return next;
}

bool EditorState::transient_saved() const
{
    const auto position = transient_tab();
    if (!position.has_value())
    {
        return false;
    }
    if (position.value() == active_)
    {
        return save_state_of(document_, history_.content_position()) == core::SaveState::saved;
    }
    const auto bundle = loaded_at(position.value());
    return bundle.has_value() &&
           save_state_of(bundle.value()->document, bundle.value()->history.content_position()) ==
               core::SaveState::saved;
}

EditorState EditorState::with_transient_replaced(core::TextBuffer text, Document document) const
{
    const auto position = transient_tab();
    if (!position.has_value() || !transient_saved())
    {
        return with_new_tab()
            .with_opened(std::move(text), std::move(document))
            .with_active_transient();
    }
    // 切り替え → 右に足して開く → 印のタブ（もうアクティブではない）を閉じる。閉じた後は新しい
    // タブが印のタブの帯の位置に来て、使った順の先頭にいる（決定 6）。もう 1 つの枠が印の文書を
    // 見ていれば、閉じる道がアクティブ（新しい文書）の先頭へ向け直す（決定 9）。
    return with_switched(position.value())
        .with_new_tab()
        .with_opened(std::move(text), std::move(document))
        .with_closed(position.value())
        .with_active_transient();
}

const core::TabRecency &EditorState::recency() const noexcept
{
    return recency_;
}

bool EditorState::tab_walking() const noexcept
{
    return tab_walk_;
}

EditorState EditorState::with_new_tab() const
{
    EditorState next(*this);
    next.parked_.insert(std::next(next.parked_.begin(), distance_of(active_)), parked_active());
    next.active_ = active_ + 1;
    next.autosave_ids_.insert(std::next(next.autosave_ids_.begin(), distance_of(next.active_)),
                              AutosaveId{next.next_autosave_id_++});
    next.spread(untitled_document(display_language_));
    // 歩きの途中なら着いたタブで確定してから、新しいタブを先頭に置く（ADR 0058 の決定 2）。
    next.recency_ =
        core::tab_recency_opened(core::tab_recency_touched(recency_, active_), next.active_);
    next.tab_walk_ = false;
    return next;
}

EditorState EditorState::with_closed(std::size_t position) const
{
    if (position >= tab_count() || tab_count() == 1)
    {
        return *this;
    }
    EditorState next(*this);
    next.recency_ = core::tab_recency_closed(recency_, position);
    // 閉じたタブが印のタブなら印も消える（ADR 0179 の決定 1・通し番号は再利用しない）。
    if (transient_.has_value() && transient_.value() == autosave_ids_.at(position))
    {
        next.transient_.reset();
    }
    next.autosave_ids_.erase(std::next(next.autosave_ids_.begin(), distance_of(position)));
    if (position != active_)
    {
        // 脇の束は帯の位置からアクティブを抜いた順なので、右側は 1 つ左へずれる。
        next.parked_.erase(std::next(next.parked_.begin(), distance_of(parked_index_of(position))));
        next.active_ = position < active_ ? active_ - 1 : active_;
        next.touch_active();
        next.restart_other_showing(autosave_ids_.at(position));
        return next;
    }
    // 右隣は脇の束の添字 active_、左隣は active_ - 1。どちらも閉じた後の帯の位置と一致する。
    const std::size_t neighbour = active_ < parked_.size() ? active_ : active_ - 1;
    const auto target = loaded_bundle(parked_.at(neighbour));
    // 隣がまだ読んでいない文書なら閉じない（読むのは controller・ADR 0059 の決定 5）。
    if (!target.has_value())
    {
        return *this;
    }
    next.parked_.erase(std::next(next.parked_.begin(), distance_of(neighbour)));
    next.active_ = neighbour;
    next.spread(*target.value());
    next.touch_active();
    next.restart_other_showing(autosave_ids_.at(position));
    return next;
}

EditorState EditorState::with_paths_moved(const core::FilePath &from,
                                          const core::FilePath &to) const
{
    EditorState next(*this);
    const auto active = moved_path(document_.path, from, to);
    if (active.has_value())
    {
        next.document_.path = active;
        next.document_.identity = moved_identity(document_.identity, from, to);
        next.language_ = language_of(next.document_);
    }
    for (ParkedTab &tab : next.parked_)
    {
        tab = std::visit([&](const auto &parked) { return next.moved_tab(parked, from, to); }, tab);
    }
    return next;
}

ParkedTab EditorState::moved_tab(const std::shared_ptr<const DocumentState> &bundle,
                                 const core::FilePath &from, const core::FilePath &to) const
{
    const auto path = moved_path(bundle->document.path, from, to);
    if (!path.has_value())
    {
        return bundle;
    }
    DocumentState moved = *bundle;
    moved.document.path = path;
    moved.document.identity = moved_identity(bundle->document.identity, from, to);
    moved.view.path = path;
    moved.view.title = core::tab_title_for(path, moved.view.save_state, display_language_);
    moved.language = language_of(moved.document);
    return std::make_shared<const DocumentState>(std::move(moved));
}

ParkedTab EditorState::moved_tab(const std::shared_ptr<const UnloadedDocument> &unloaded,
                                 const core::FilePath &from, const core::FilePath &to) const
{
    const auto path = moved_path(unloaded->path, from, to);
    if (!path.has_value())
    {
        return unloaded;
    }
    UnloadedDocument moved = *unloaded;
    moved.path = path.value();
    moved.view.path = path;
    moved.view.title = core::tab_title_for(path, moved.view.save_state, display_language_);
    return std::make_shared<const UnloadedDocument>(std::move(moved));
}

EditorState EditorState::with_paths_missing(const core::FilePath &gone) const
{
    EditorState next(*this);
    // 名前だけでまだ書いていない文書（unwritten・#2251）は、消えたファイルではないのでそのまま。
    if (document_.path.has_value() && ever_on_disk(document_.disk) &&
        core::folder_contains(gone, document_.path.value()))
    {
        next.document_.disk = DiskState::missing;
    }
    for (ParkedTab &tab : next.parked_)
    {
        const auto *loaded = std::get_if<std::shared_ptr<const DocumentState>>(&tab);
        const auto &path = loaded != nullptr ? (*loaded)->document.path : std::nullopt;
        if (path.has_value() && ever_on_disk((*loaded)->document.disk) &&
            core::folder_contains(gone, path.value()))
        {
            DocumentState missing = **loaded;
            missing.document.disk = DiskState::missing;
            tab = std::make_shared<const DocumentState>(std::move(missing));
        }
    }
    return next;
}

EditorState EditorState::with_tab_moved(std::size_t position) const
{
    if (position >= tab_count() || position == active_)
    {
        return *this;
    }
    EditorState next(*this);
    const AutosaveId moved = autosave_ids_.at(active_);
    next.autosave_ids_.erase(std::next(next.autosave_ids_.begin(), distance_of(active_)));
    next.autosave_ids_.insert(std::next(next.autosave_ids_.begin(), distance_of(position)), moved);
    next.recency_ = core::tab_recency_opened(
        core::tab_recency_closed(core::tab_recency_touched(recency_, active_), active_), position);
    next.active_ = position;
    next.tab_walk_ = false;
    next.hovered_.reset();
    return next;
}

// ---------------------------------------------------------------- 枠（ADR 0148）

const SplitState &EditorState::split() const noexcept
{
    return split_;
}

PaneView EditorState::active_pane() const
{
    return PaneView{autosave_ids_.at(active_), selection_.caret,  caret_affinity_,
                    scroll_.first_visible,     scroll_.first_row, scroll_.horizontal,
                    vim_.wanted_column};
}

void EditorState::spread_pane(const PaneView &view)
{
    selection_ = core::collapsed_at(core::Offset{std::min(view.caret.value, text_.size_bytes())});
    caret_affinity_ = view.affinity;
    scroll_ =
        ScrollState{view.first_visible, scroll_.visible_lines, view.first_row, view.horizontal};
    vim_ = core::vim_switched_document(vim_, view.wanted_column, vim_.scroll_lines);
}

void EditorState::restart_other_showing(AutosaveId tab)
{
    const PaneView *other = pane_of(split_.other);
    if (other == nullptr || !(other->tab == tab))
    {
        return;
    }
    split_.other = PaneView{autosave_ids_.at(active_),
                            core::Offset{0},
                            core::CaretAffinity::leading,
                            core::LineNumber{first_line},
                            0,
                            0,
                            std::nullopt};
}

EditorState EditorState::with_split(core::SplitLayout layout) const
{
    if (layout == core::SplitLayout::none || split_.other.has_value())
    {
        return *this;
    }
    EditorState next(*this);
    next.split_ = SplitState{layout, core::PaneSide::first, active_pane()};
    return next;
}

EditorState EditorState::with_pane_swapped() const
{
    const PaneView *shown = pane_of(split_.other);
    // プレビューの枠へは移らない（ADR 0155 の決定 4・知らせは controller）。
    if (shown == nullptr)
    {
        return *this;
    }
    const PaneView other = *shown;
    const PaneView leaving = active_pane();
    if (other.tab == leaving.tab)
    {
        // 同じ文書は動かさない。枠を移ると INSERT の単位も閉じる（タブの切り替えと同じ）。
        EditorState next(*this);
        next.history_ = history_.sealed();
        next.spread_pane(other);
        next.split_.other = leaving;
        next.split_.active_side = opposite_side(split_.active_side);
        return next;
    }
    const auto position = position_of(autosave_ids_, other.tab);
    const auto target = position.and_then([this](std::size_t at) { return loaded_at(at); });
    // まだ読んでいない文書へは移らない（読むのは controller の reach_tab・決定 2）。
    if (!position.has_value() || position.value() == active_ || !target.has_value())
    {
        return *this;
    }
    EditorState next = switched_to(position.value(), *target.value());
    next.touch_active();
    next.spread_pane(other);
    next.split_.other = leaving;
    next.split_.active_side = opposite_side(split_.active_side);
    return next;
}

EditorState EditorState::with_side_flipped() const
{
    if (!split_.other.has_value())
    {
        return *this;
    }
    EditorState next(*this);
    next.split_.active_side = opposite_side(split_.active_side);
    return next;
}

EditorState EditorState::without_split() const
{
    EditorState next(*this);
    next.split_ = SplitState{};
    return next;
}

EditorState EditorState::with_split_share(core::SplitShare share) const
{
    if (split_.layout == core::SplitLayout::none)
    {
        return *this;
    }
    EditorState next(*this);
    next.split_.share = share;
    return next;
}

EditorState EditorState::with_other_at(core::Offset caret, core::Offset top_start,
                                       const core::TextBuffer &after) const
{
    // プレビューは編集でずらさない（錨は次の frame で追従し直す・ADR 0155 の決定 12）。
    const PaneView *shown = pane_of(split_.other);
    if (shown == nullptr || !(shown->tab == autosave_ids_.at(active_)))
    {
        return *this;
    }
    EditorState next(*this);
    PaneView other = *shown;
    const core::TextPosition top = after.position_of(top_start);
    // 先頭行の行頭が削除の中に畳まれて別の行の途中へ来たら、画面行も行の先頭へ戻す。
    if (top.column.value != 0)
    {
        other.first_row = 0;
    }
    other.first_visible = top.line;
    other.caret = caret;
    next.split_.other = other;
    return next;
}

EditorState EditorState::with_other_scrolled(core::LineNumber first_visible,
                                             std::size_t first_row) const
{
    const PaneView *shown = pane_of(split_.other);
    if (shown == nullptr)
    {
        return *this;
    }
    PaneView other = *shown;
    other.first_visible = first_visible;
    other.first_row = first_row;
    EditorState next(*this);
    next.split_.other = other;
    return next;
}

const PaneView *EditorState::other_pane() const noexcept
{
    return pane_of(split_.other);
}

const PreviewView *EditorState::preview() const noexcept
{
    return preview_of(split_.other);
}

EditorState EditorState::with_preview(PreviewView view) const
{
    EditorState next(*this);
    if (split_.layout == core::SplitLayout::none)
    {
        next.split_.layout = core::SplitLayout::vertical;
        next.split_.active_side = core::PaneSide::first;
    }
    next.split_.other = std::move(view);
    return next;
}

const PreviewView *EditorState::full_preview() const noexcept
{
    return full_preview_.has_value() ? &full_preview_.value() : nullptr;
}

const PreviewView *EditorState::shown_preview() const noexcept
{
    return full_preview_.has_value() ? &full_preview_.value() : preview();
}

EditorState EditorState::with_shown_preview(PreviewView view) const
{
    if (!full_preview_.has_value())
    {
        return with_preview(std::move(view));
    }
    EditorState next(*this);
    next.full_preview_ = std::move(view);
    return next;
}

PreviewPlacement EditorState::preview_placement() const noexcept
{
    if (full_preview_.has_value())
    {
        return PreviewPlacement::full;
    }
    return preview() != nullptr ? PreviewPlacement::side : PreviewPlacement::off;
}

EditorState EditorState::with_full_preview(PreviewView fresh) const
{
    if (full_preview_.has_value())
    {
        return *this;
    }
    EditorState next(*this);
    const PreviewView *side = preview();
    if (side == nullptr)
    {
        // 本文の枠のもう 1 つは隠して保つ（改訂 15）。
        next.full_return_ = PreviewPlacement::off;
        // 側のプレビューが無かったので、全面から側へ出るときは等分から（古い比を持ち越さない）。
        next.full_return_share_ = core::SplitShare{};
        next.full_preview_ = std::move(fresh);
        return next;
    }
    next.full_return_ = PreviewPlacement::side;
    next.full_return_layout_ = split_.layout;
    next.full_return_side_ = split_.active_side;
    // 境界の比も覚え、側へ戻るときに置き直す（#1973・ADR 0148 の 2026-11-22 の追補）。
    next.full_return_share_ = split_.share;
    next.full_preview_ = *side;
    next.split_ = SplitState{};
    return next;
}

EditorState EditorState::without_full_preview(PreviewPlacement placement) const
{
    if (!full_preview_.has_value())
    {
        return *this;
    }
    EditorState next(*this);
    switch (placement)
    {
    case PreviewPlacement::full:
        return *this;
    case PreviewPlacement::off:
        next.full_preview_.reset();
        return next;
    case PreviewPlacement::side:
        break;
    }
    PreviewView view = std::move(next.full_preview_).value();
    next.full_preview_.reset();
    // 選択は全面の間だけのもの（ADR 0155 の改訂 18）。側の枠へは持ち込まない。
    view.selection.reset();
    // 全面の間に本文の枠を分けていれば、その配置のまま本文の枠をプレビューに置き換える（決定 3 の
    // 開くと同じ）。1 枠なら全面の前の配置と側で分ける。
    if (next.split_.layout == core::SplitLayout::none)
    {
        next.split_.layout = full_return_layout_;
        next.split_.active_side = full_return_side_;
        next.split_.share = full_return_share_;
    }
    next.split_.other = std::move(view);
    return next;
}

PreviewPlacement EditorState::full_preview_return() const noexcept
{
    return full_return_;
}

std::optional<const DocumentState *> EditorState::other_pane_document() const
{
    const PaneView *shown = pane_of(split_.other);
    if (shown == nullptr)
    {
        return std::nullopt;
    }
    if (shown->tab == autosave_ids_.at(active_))
    {
        return std::optional<const DocumentState *>{nullptr};
    }
    const auto position = position_of(autosave_ids_, shown->tab);
    const auto target = position.and_then([this](std::size_t at) { return loaded_at(at); });
    if (!target.has_value())
    {
        return std::nullopt;
    }
    return target.value().get();
}

const core::TextBuffer *EditorState::other_pane_text() const
{
    const auto document = other_pane_document();
    if (!document.has_value())
    {
        return nullptr;
    }
    return document.value() == nullptr ? &text_ : &document.value()->text;
}

std::optional<EditorState> EditorState::other_pane_state() const
{
    const auto document = other_pane_document();
    const PaneView *shown = pane_of(split_.other);
    if (!document.has_value() || shown == nullptr)
    {
        return std::nullopt;
    }
    EditorState pane(*this);
    if (document.value() != nullptr)
    {
        pane.spread(*document.value());
    }
    pane.spread_pane(*shown);
    pane.composition_.reset();
    pane.command_input_.reset();
    pane.search_preview_.reset();
    pane.visual_command_line_ = false;
    pane.command_register_wait_ = false;
    return pane;
}
} // namespace nenenib::application
