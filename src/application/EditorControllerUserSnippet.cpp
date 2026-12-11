// 自分で登録するスニペット（ADR 0205・#2264）。フォルダを読むのは SnippetPort（worker）の 1 本で、
// 頼むのは最初の frame の後（snippettab か snippettabvim がオンのとき・#2273）・補完の面を最初に
// 開くとき・F1 の「スニペットを読み直す」だけ。読んだ列は controller が
// 持ち、手で開いた補完の面の候補（読んだ順・言語サーバーの候補の後・本文の語の前）と、通常モード
// （Vim の INSERT はスイッチ snippettabvim）の prefix ＋ Tab の展開に使う。入れるのは
// insert_snippet と同じ穴埋めの 1 本（変数の値つきで読み直す）。読み・引き・変数の文法は core
// の純関数で、ここは 時機と入口だけを決める。
#include "EditorController.hpp"

#include "CompletionEntry.hpp"
#include "CompletionSession.hpp"
#include "CompletionSource.hpp"
#include "DisplayText.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "LineNumber.hpp"
#include "LspLanguageId.hpp"
#include "LspSnippet.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenSnippetFolder.hpp"
#include "QuantityText.hpp"
#include "ReloadSnippets.hpp"
#include "SnippetVariable.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetLimits.hpp"
#include "UserSnippetNotice.hpp"
#include "UserSnippetProblem.hpp"
#include "UserSnippetRead.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimMode.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
[[nodiscard]] bool tab_character(const core::VimKey &key) noexcept
{
    const auto *character = std::get_if<core::VimCharacter>(&key);
    return character != nullptr && character->code == U'\t';
}

// 知らせ 1 つの文の名前。
[[nodiscard]] core::UiMessage notice_message(core::UserSnippetProblem problem) noexcept
{
    switch (problem)
    {
    case core::UserSnippetProblem::unreadable:
        return core::UiMessage::notice_snippet_unreadable;
    case core::UserSnippetProblem::too_large:
        return core::UiMessage::notice_snippet_too_large;
    case core::UserSnippetProblem::not_json:
        return core::UiMessage::notice_snippet_not_json;
    case core::UserSnippetProblem::not_object:
        return core::UiMessage::notice_snippet_not_object;
    case core::UserSnippetProblem::skipped_items:
        return core::UiMessage::notice_snippet_skipped_items;
    case core::UserSnippetProblem::too_many_files:
        return core::UiMessage::notice_snippet_too_many_files;
    case core::UserSnippetProblem::too_many_snippets:
        return core::UiMessage::notice_snippet_too_many;
    }
    std::unreachable();
}

// 知らせの {1}（上限の大きさ・飛ばした数・上限の数）。
[[nodiscard]] std::string notice_amount(const core::UserSnippetNotice &notice)
{
    switch (notice.problem)
    {
    case core::UserSnippetProblem::too_large:
        return core::binary_size_text(core::user_snippet_file_bytes);
    case core::UserSnippetProblem::skipped_items:
        return std::to_string(notice.count);
    case core::UserSnippetProblem::too_many_files:
        return std::to_string(core::user_snippet_file_limit);
    case core::UserSnippetProblem::too_many_snippets:
        return std::to_string(core::user_snippet_limit);
    case core::UserSnippetProblem::unreadable:
    case core::UserSnippetProblem::not_json:
    case core::UserSnippetProblem::not_object:
        return {};
    }
    std::unreachable();
}

// ファイルの名前から最後の拡張子を落とした名前（`TM_FILENAME_BASE`）。
[[nodiscard]] std::string_view base_name(std::string_view name) noexcept
{
    // 後ろから歩く（STL の後ろ向きの検索は application の許可シンボルに無い・ARC-003）。
    for (std::size_t dot = name.size(); dot > 1; --dot)
    {
        if (name[dot - 1] == '.')
        {
            return name.substr(0, dot - 1);
        }
    }
    return name;
}
} // namespace

void EditorController::request_user_snippets()
{
    if (user_snippets_requested_)
    {
        return;
    }
    user_snippets_requested_ = true;
    read_user_snippets();
}

// 最初の frame の合図（FirstFramePresented）は、窓が節目 frame_presented（起動の速さの節目
// startup-first-frame・startup-window-shown・open-large-file-16mib の終わり）を打った後に 1 回だけ
// 送る（EditorWindow::signal_first_frame・device の差し替えと 2 回目からの frame では送らない）。
// first_frame_presented_ はその合図でだけ立つので、ここで頼む読みは最初の frame
// までの道に入らない。
void EditorController::settle_user_snippet_read()
{
    if (!first_frame_presented_ || user_snippets_requested_ ||
        (!core::feature_enabled(state_.settings(), core::EditorFeature::snippet_tab) &&
         !core::feature_enabled(state_.settings(), core::EditorFeature::snippet_tab_vim)))
    {
        return;
    }
    request_user_snippets();
}

void EditorController::read_user_snippets()
{
    if (user_snippets_reading_)
    {
        user_snippets_again_ = true;
        return;
    }
    user_snippets_reading_ = true;
    ports_.snippets.request();
}

void EditorController::accept(const ReloadSnippets &)
{
    user_snippets_requested_ = true;
    user_snippets_reloading_ = true;
    read_user_snippets();
}

void EditorController::accept(const OpenSnippetFolder &)
{
    ++snippet_folder_opens_;
    ports_.snippets.open_folder();
}

// 頼んでいなければ口を呼ばない（静かな道・決定 5）。読みは届いた結果だけを採り（続けて頼んだら最後
// の結果）、1 つも無ければ列を持たない（prefix ＋ Tab が入口の 1 分岐で抜ける）。
void EditorController::collect_user_snippets()
{
    if (snippet_folder_opens_ > 0)
    {
        const auto opened = ports_.snippets.collect_opened();
        snippet_folder_opens_ -= std::min(snippet_folder_opens_, opened.size());
        if (std::ranges::any_of(opened, [](const auto &result) { return !result.has_value(); }))
        {
            state_ = state_.with_command_message(
                ui_notice(core::UiMessage::notice_snippet_folder_failed));
        }
    }
    if (!user_snippets_reading_)
    {
        return;
    }
    auto book = ports_.snippets.collect();
    if (!book.has_value())
    {
        return;
    }
    user_snippets_reading_ = false;
    // 読みの途中で読み直しを頼まれていたら、届いた古い結果は捨ててもう 1 回読む。
    if (std::exchange(user_snippets_again_, false))
    {
        read_user_snippets();
        return;
    }
    const bool reloaded = std::exchange(user_snippets_reloading_, false);
    notice_user_snippets(book.value(), reloaded);
    user_snippets_ = book.value().snippets.empty()
                         ? nullptr
                         : std::make_shared<const std::vector<core::UserSnippet>>(
                               std::move(book.value().snippets));
}

// 知らせは最初の 1 つと残りの数の 1 行（面を開くたびには出さない・読んだときの 1 回だけ）。読み
// 直しの操作で何も断らなかったら、読んだ数を知らせる。
void EditorController::notice_user_snippets(const core::UserSnippetBook &book, bool reloaded)
{
    if (book.notices.empty())
    {
        if (reloaded)
        {
            state_ = state_.with_command_message(ui_notice(
                core::UiMessage::notice_snippets_reloaded, {std::to_string(book.snippets.size())}));
        }
        return;
    }
    const core::UserSnippetNotice &first = book.notices.front();
    const std::string amount = notice_amount(first);
    std::string line = core::ui_text_filled(notice_message(first.problem),
                                            state_.display_language(), {first.file, amount});
    if (book.notices.size() > 1)
    {
        line = core::ui_text_filled(core::UiMessage::notice_snippet_more, state_.display_language(),
                                    {line, std::to_string(book.notices.size() - 1)});
    }
    // ファイルの名前は長さも字も使う人の物なので、知らせの 1 行の上限で切る。
    auto shown = core::clipped_display_text(line);
    state_ = state_.with_command_message(
        shown.has_value() ? std::move(shown).value()
                          : ui_notice(core::UiMessage::notice_snippet_unreadable, {"?"}));
}

std::string_view EditorController::snippet_language() const
{
    const auto &path = state_.document().path;
    return core::lsp_language_id(state_.language(),
                                 path.has_value() ? path.value().text() : std::string_view{});
}

// 手で開いた通常モードの面だけ（Vim の Ctrl-n の面と、打鍵で自動に開いた面には出さない・決定 7）。
void EditorController::offer_user_snippets(CompletionSession &session) const
{
    if (user_snippets_ == nullptr || !session.by_hand || state_.mode() != core::EditMode::ordinary)
    {
        return;
    }
    for (core::UserSnippetOffer &offer :
         core::user_snippet_offers(*user_snippets_, snippet_language()))
    {
        session.snippets.push_back(std::move(offer.entry));
        session.snippet_sources.push_back(offer.snippet);
    }
    session.snippet_book = user_snippets_;
}

bool EditorController::chose_user_snippet(const CompletionSession &session, std::size_t row,
                                          const core::OffsetRange &range)
{
    const std::size_t position = session.shown.at(row);
    if (session.entries.at(position).source != core::CompletionSource::user_snippet ||
        session.snippet_book == nullptr || position < session.server.size())
    {
        return false;
    }
    const std::size_t offered = position - session.server.size();
    if (offered >= session.snippet_sources.size())
    {
        return false;
    }
    // 面を閉じると session が消えるので、入れるスニペットは借りている列ごと先に持つ。
    const auto book = session.snippet_book;
    const core::UserSnippet &snippet = book->at(session.snippet_sources.at(offered));
    close_completion();
    insert_user_snippet(range, snippet);
    return true;
}

void EditorController::insert_user_snippet(const core::OffsetRange &range,
                                           const core::UserSnippet &snippet)
{
    const std::vector<core::SnippetVariable> variables = snippet_variables(range.begin);
    insert_read_snippet(range, core::lsp_snippet(snippet.body, variables));
}

// 決定 6 の変数（文書とキャレットの行から引ける純な値だけ）。`TM_SELECTED_TEXT` は空（選択が
// あれば展開しない）、日時・クリップボード・乱数は入れない（core
// は時刻と乱数に触れない）。キャレット の行が本文の上限より長ければ `TM_CURRENT_LINE`
// は空（既定の字）。
std::vector<core::SnippetVariable> EditorController::snippet_variables(core::Offset at) const
{
    const auto &text = state_.text();
    const core::LineNumber line = text.line_containing(at);
    const core::Offset start = text.line_start(line);
    const core::Offset end = text.line_end(line);
    const auto &path = state_.document().path;
    const std::string_view full = path.has_value() ? path.value().text() : std::string_view{};
    const std::string_view name = path.has_value() ? path.value().file_name() : std::string_view{};
    // 根の直下は区切りを残す（`C:\a.txt` は `C:\`・#2264 のレビュー n9）。
    std::string directory(full.size() > name.size() ? full.substr(0, full.size() - name.size() - 1U)
                                                    : std::string_view{});
    if (directory.ends_with(':'))
    {
        directory.push_back('\\');
    }
    return {{"TM_FILENAME", std::string(name)},
            {"TM_FILENAME_BASE", std::string(base_name(name))},
            {"TM_DIRECTORY", directory},
            {"TM_FILEPATH", std::string(full)},
            // LineNumber は 1 から数える（1 行目で 1 と 0・VS Code と同じ・#2269）。
            {"TM_LINE_NUMBER", std::to_string(line.value)},
            {"TM_LINE_INDEX", std::to_string(line.value - 1U)},
            {"TM_CURRENT_LINE", end.value - start.value <= core::user_snippet_body_bytes
                                    ? text.text_range(start, end)
                                    : std::string{}}};
}

// 通常モードの Tab（accept(ShiftIndent) の穴埋めの後・字下げの前）。
bool EditorController::snippet_prefix_took()
{
    if (user_snippets_ == nullptr)
    {
        return false;
    }
    const auto &selection = state_.selection();
    if (state_.mode() != core::EditMode::ordinary ||
        !core::feature_enabled(state_.settings(), core::EditorFeature::snippet_tab) ||
        completion_active() || snippet_.has_value() || selection.anchor != selection.caret ||
        keeps_plain_indent_keys())
    {
        return false;
    }
    return expanded_prefix();
}

// Vim の INSERT の打った Tab（打った鍵の入口・穴埋めの後・`map` の表の前）。録画中・変換中・面の
// 間・`map` の左辺の待ち・engine が次の鍵を待つ間・矩形の INSERT の間（engine の外で入れると Esc の
// 写しが 1 行目だけになる・Tab の字は写る・#2269 のレビュー m2）は取らない。再生・`:normal!`・IME
// の確定の鍵は 打った鍵の入口を通らない。
bool EditorController::vim_snippet_prefix_took(const core::VimKey &key)
{
    if (user_snippets_ == nullptr || !tab_character(key))
    {
        return false;
    }
    const core::VimState &vim = state_.vim();
    if (state_.mode() != core::EditMode::vim || vim.mode != core::VimMode::insert ||
        !core::feature_enabled(state_.settings(), core::EditorFeature::snippet_tab_vim) ||
        vim.macro_recording.has_value() || vim.block_insert.has_value() ||
        state_.composition().has_value() || vim.insert_completion != nullptr ||
        completion_active() || snippet_.has_value() || !state_.key_map_pending().empty() ||
        vim_waits_for_key() || replay_depth_.has_value())
    {
        return false;
    }
    return expanded_prefix();
}

bool EditorController::expanded_prefix()
{
    const core::Offset caret = state_.selection().caret;
    const core::Offset start = completion_word_start();
    if (start == caret)
    {
        return false;
    }
    const auto found = core::user_snippet_for_prefix(*user_snippets_, snippet_language(),
                                                     state_.text().text_range(start, caret));
    if (!found.has_value())
    {
        return false;
    }
    // 展開の途中で列が読み直されても、入れるスニペットは借りた列のまま。隠れた面（#2257 の出し直し
    // を待つ間）は無い物として扱い、展開の前に閉じる（#2264 のレビュー m5）。
    const auto book = user_snippets_;
    close_completion();
    insert_user_snippet(core::OffsetRange{start, caret}, book->at(found.value()));
    return true;
}
} // namespace nenenib::application
