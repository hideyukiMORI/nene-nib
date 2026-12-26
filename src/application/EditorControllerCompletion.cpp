// 補完の面（ADR 0190 の決定 1・2・5・ADR 0169 の決定 3〜5）。開く・絞る・選ぶ・確定・閉じるの群。
// Vim の INSERT の補完（#1845）は engine が形を持ち、ここは候補の写しを engine に置く所
// （offer_vim_completion）と、engine の状態を面に写す所（follow_vim_completion）だけを持つ。
// Vim の INSERT で打鍵が自動に開く面（#1962・ADR 0190 の 2026-11-23 の追補）は engine の外で、
// 通常モードの自動の面と同じ道で絞り、Ctrl-n / Ctrl-p から engine の補完へ移る。
// 候補を並べるのと絞るのは core::completion_entries / completion_matches（前方一致の後にあいまいな
// 候補・#2328）、本文の語は
// insert_completion_list（席 W の入口）、LSP の要求と答えは段 A の request_completion と
// language_answers の 1 本ずつで、ここは CompletionSession を動かすだけ。面が開いている間の打鍵は
// 本文へ通し（Ctrl+P の面とは違う）、意図の出口（settle_completion）が絞り直す。
#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "ChooseCompletion.hpp"
#include "CloseCompletion.hpp"
#include "CompletionCandidates.hpp"
#include "CompletionChoice.hpp"
#include "CompletionCommitKey.hpp"
#include "CompletionDirection.hpp"
#include "CompletionEdits.hpp"
#include "CompletionEntries.hpp"
#include "CompletionEntry.hpp"
#include "CompletionFace.hpp"
#include "CompletionGhost.hpp"
#include "CompletionNoteTexts.hpp"
#include "CompletionRowView.hpp"
#include "CompletionSession.hpp"
#include "CompletionSource.hpp"
#include "CompletionStep.hpp"
#include "CompletionView.hpp"
#include "DeleteDirection.hpp"
#include "DeleteText.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorControllerDetail.hpp"
#include "EditorFeature.hpp"
#include "EditorFrame.hpp"
#include "EditorState.hpp"
#include "FeatureCosts.hpp"
#include "GhostText.hpp"
#include "InsertText.hpp"
#include "LanguageAnswers.hpp"
#include "LanguageCompletion.hpp"
#include "LanguageServerPhase.hpp"
#include "LanguageServerSlot.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "LineView.hpp"
#include "LspCompletionList.hpp"
#include "LspDiagnostics.hpp"
#include "LspPosition.hpp"
#include "LspRange.hpp"
#include "LspRequestKind.hpp"
#include "LspSnippet.hpp"
#include "LspSnippetStop.hpp"
#include "LspTextEdit.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "OpenCompletion.hpp"
#include "ScopedValue.hpp"
#include "ScrollCompletion.hpp"
#include "StepCompletion.hpp"
#include "SyntaxLines.hpp"
#include "UiMessage.hpp"
#include "Utf8.hpp"
#include "VimBlockEdit.hpp"
#include "VimCharacter.hpp"
#include "VimCompletionOffer.hpp"
#include "VimKey.hpp"
#include "VimKeyPress.hpp"
#include "VimKeySource.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"
#include "VimStepSource.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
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
// 語の頭からキャレットまでのバイト数の上限。これを越えて打ったら面を閉じる（絞り直しのたびに
// 写す量を行の長さに比例させない）。
constexpr std::size_t typed_limit = 1024;

[[nodiscard]] bool is_completion_intent(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<OpenCompletion>(intent) ||
           std::holds_alternative<StepCompletion>(intent) ||
           std::holds_alternative<ChooseCompletion>(intent) ||
           std::holds_alternative<CloseCompletion>(intent) ||
           std::holds_alternative<ScrollCompletion>(intent);
}

// 面を開いたまま受ける意図（ADR 0190 の決定 5）。面の意図・文字の入力・手前への削除（絞り直す）と、
// 使う人の操作でない意図（合図・窓の寸法・帯の hover）。ほかの使う人の操作（キャレットの移動・
// クリック・ホイール・タブの切り替え・undo・変換・モードの切り替え…）は写す前に面を閉じる。
// Vim のモードの面（#1845）は engine が持つので、開いたまま受けるのは Vim の鍵（何で閉じるかは
// engine が決める）・面の行のクリックとホイール・使う人の操作でない意図だけ。
[[nodiscard]] bool keeps_completion(const EditorIntent &intent, core::EditMode mode) noexcept
{
    switch (mode)
    {
    case core::EditMode::vim:
        return std::holds_alternative<VimKeyPress>(intent) ||
               std::holds_alternative<ChooseCompletion>(intent) ||
               std::holds_alternative<StepCompletion>(intent) ||
               std::holds_alternative<ScrollCompletion>(intent) ||
               detail::not_user_operation(intent);
    case core::EditMode::ordinary:
        break;
    }
    const auto *deleted = std::get_if<DeleteText>(&intent);
    return is_completion_intent(intent) || std::holds_alternative<InsertText>(intent) ||
           (deleted != nullptr && deleted->direction == core::DeleteDirection::backward) ||
           detail::not_user_operation(intent);
}

// 面に出す行があるか。自動で開いた面（triggerCharacters）は LSP の候補が当たっているときだけ出す
// （本文の語だけで `.` のたびに面を出さない）。LSP の候補は列の先頭にある。面が見えるか（鍵と描画）
// を問う所はこれではなく shows を読む（#2257）。
[[nodiscard]] bool has_rows(const CompletionSession &session) noexcept
{
    if (session.shown.empty())
    {
        return false;
    }
    return session.by_hand || session.entries.at(session.shown.front()).source ==
                                  core::CompletionSource::language_server;
}

// 面を持ち続けるか。出す行があるか、LSP の答えを待っている（届いて候補があれば出す）。
[[nodiscard]] bool alive(const CompletionSession &session) noexcept
{
    return has_rows(session) || session.awaiting;
}

// 自動で開いた面（engine の外）で、使う人がまだ選ぶ行を動かしていないか（#1971）。面はどの行も
// 選ばずに出し、Tab はいちばん上の候補で確定し、Enter は確定しない。選んでいる位置 selected は
// 先頭のまま（Tab と行の名指しの無い確定が読む）。
// 説明の欄の元が同じ候補か（#2337・整えた覚えを使い回すか）。
// detail は説明の欄に使う `detail`（候補のもの・無ければ説明の resolve の答えのもの・#2347）。
[[nodiscard]] bool same_note_source(const core::CompletionEntry &kept,
                                    const core::CompletionEntry &entry, std::string_view detail)
{
    return kept.label == entry.label && kept.source == entry.source && kept.detail == detail &&
           kept.documentation.text == entry.documentation.text &&
           kept.documentation.markdown == entry.documentation.markdown &&
           std::ranges::equal(kept.additional_edits, entry.additional_edits,
                              [](const core::LspTextEdit &left, const core::LspTextEdit &right)
                              { return left.new_text == right.new_text; });
}

[[nodiscard]] bool awaits_choice(const CompletionSession &session) noexcept
{
    return !session.by_hand && !session.stepped;
}

// まだ選んでいない面の最初の 1 歩（先頭の前から動く）。下と PageDown は先頭の側から、上は最後の行、
// PageUp は先頭で止まる。count は 1 以上。
[[nodiscard]] std::size_t first_choice(std::size_t count, CompletionStep step) noexcept
{
    switch (step)
    {
    case CompletionStep::previous:
        return count - 1;
    case CompletionStep::next:
    case CompletionStep::page_previous:
        return 0;
    case CompletionStep::page_next:
        return std::min(core::completion_face_rows, count) - 1;
    }
    std::unreachable();
}

// engine の補完の中の 1 つの面の歩が、Ctrl-n / Ctrl-p の何歩か（#2024）。selected が size 以上なら
// 元の接頭辞（輪の端）。PageDown / PageUp は面の行数ぶんで列の端で止まる。
[[nodiscard]] std::size_t engine_steps(CompletionStep step, std::size_t selected,
                                       std::size_t size) noexcept
{
    const bool original = selected >= size;
    switch (step)
    {
    case CompletionStep::previous:
    case CompletionStep::next:
        return 1;
    case CompletionStep::page_next:
        return std::min(core::completion_face_rows, original ? size : size - 1 - selected);
    case CompletionStep::page_previous:
        return original ? 0 : std::min(core::completion_face_rows, selected);
    }
    std::unreachable();
}

[[nodiscard]] bool is_tab(const core::VimKey &key) noexcept
{
    const auto *character = std::get_if<core::VimCharacter>(&key);
    return character != nullptr && character->code == U'\t';
}

[[nodiscard]] bool is_special(const core::VimKey &key, core::VimSpecialKey wanted) noexcept
{
    const auto *special = std::get_if<core::VimSpecialKey>(&key);
    return special != nullptr && *special == wanted;
}

// 選んでいる行が見えるように送った窓の先頭。
[[nodiscard]] std::size_t window_first(std::size_t first, std::size_t selected) noexcept
{
    if (selected < first)
    {
        return selected;
    }
    return selected >= first + core::completion_face_rows
               ? selected + 1 - core::completion_face_rows
               : first;
}

// 上下は回り込み、PageUp / PageDown は面の行数ぶんで端に止まる（Ctrl+P の面と同じ）。count は
// 1 以上。
[[nodiscard]] std::size_t stepped_row(std::size_t selected, std::size_t count,
                                      CompletionStep step) noexcept
{
    switch (step)
    {
    case CompletionStep::previous:
        return (selected + count - 1) % count;
    case CompletionStep::next:
        return (selected + 1) % count;
    case CompletionStep::page_previous:
        return selected - std::min(selected, core::completion_face_rows);
    case CompletionStep::page_next:
        return std::min(selected + core::completion_face_rows, count - 1);
    }
    std::unreachable();
}

// 持っている候補の列を打った分 typed で絞る（本文を走らない）。選んでいる行と窓は先頭へ戻し、
// 「使う人が選ぶ行を動かした」の印も下ろす（絞った後に届いた答えは先頭を選ぶ・#1844 の R5）。
void narrow(CompletionSession &session, std::string_view typed)
{
    session.shown = core::completion_matches(session.entries, typed);
    session.narrowed.assign(typed);
    session.selected = 0;
    session.first = 0;
    session.stepped = false;
    session.detailed =
        std::ranges::any_of(session.shown, [&session](std::size_t position)
                            { return !session.entries.at(position).detail.empty(); });
}

// LSP の候補か本文の語が変わったときに候補の列を作り直し、打った分 typed で絞る。
void arrange(CompletionSession &session, std::string_view typed)
{
    session.entries = core::completion_entries(session.server, session.snippets, session.words);
    narrow(session, typed);
}

// 名前と出どころが same と同じ候補を選び直し、動かした印を立て直す（無ければ先頭のまま）。
void reselect(CompletionSession &session, const core::CompletionEntry &same)
{
    const auto found =
        std::ranges::find_if(session.shown,
                             [&session, &same](std::size_t position)
                             {
                                 const auto &entry = session.entries.at(position);
                                 return entry.label == same.label && entry.source == same.source;
                             });
    if (found != session.shown.end())
    {
        session.selected = static_cast<std::size_t>(found - session.shown.begin());
        session.first = window_first(0, session.selected);
        session.stepped = true;
    }
}

// lines 行送った窓の先頭（正は下）。候補が面の行数以下なら 0 のまま。
[[nodiscard]] std::size_t scrolled_first(std::size_t first, std::size_t count,
                                         std::int32_t lines) noexcept
{
    const std::size_t last = count - std::min(count, core::completion_face_rows);
    const auto moved = static_cast<std::int64_t>(first) + lines;
    return static_cast<std::size_t>(
        std::clamp<std::int64_t>(moved, 0, static_cast<std::int64_t>(last)));
}

// 確定で入れる平文。LSP の本文の改行（LF か CRLF）は文書の改行の形にする（ARC-009）。CR は
// 1 バイトずつ落とす（std::erase は MSVC STL の __std_remove_1 を application
// の外へ出す・ARC-003）。
[[nodiscard]] std::string inserted_text(std::string_view text, std::string_view newline)
{
    std::string plain;
    plain.reserve(text.size());
    for (const char byte : text)
    {
        if (byte != '\r')
        {
            plain.push_back(byte);
        }
    }
    return detail::with_document_newlines(plain, newline);
}

// 穴埋めの字の頭の skipped
// バイト（語の頭より前の字）を落とし、場所をその分だけ前へ寄せる（#2258）。
// 落とす所に掛かる場所があれば何も変えず偽。
bool snippet_skipped(core::LspSnippet &placed, std::size_t skipped)
{
    const bool kept = std::ranges::all_of(placed.stops, [skipped](const core::LspSnippetStop &stop)
                                          { return stop.begin >= skipped; });
    if (!kept || placed.text.size() < skipped)
    {
        return false;
    }
    for (core::LspSnippetStop &stop : placed.stops)
    {
        stop.begin -= skipped;
        stop.end -= skipped;
    }
    placed.text = placed.text.substr(skipped);
    return true;
}
} // namespace

bool EditorController::completion_active() const noexcept
{
    return completion_.has_value() && shows(completion_.value());
}

bool EditorController::completion_open() const noexcept
{
    return completion_.has_value();
}

void EditorController::close_completion_before(const EditorIntent &intent)
{
    if (completion_.has_value() && !keeps_completion(intent, state_.mode()))
    {
        close_completion();
    }
}

// 面を閉じる 1 か所。表に残っている補完の要求を取り消し、届いていた補完の答えを状態から消す
// （ADR 0190 の決定 1）。取り消しは awaiting に依らない（出し直しを送れなかった後も前の要求が表に
// 残り得るので、遅れた答えが面の無い状態に置かれる筋を閉じる・#1844 の R6）。
void EditorController::close_completion()
{
    if (!completion_.has_value())
    {
        return;
    }
    // 補完の要求はどの席に残っていても取り消す（席は文書の言語ごと・段 S2）。
    for (const LanguageServerSlot slot : language_server_slots)
    {
        cancel_lsp_requests(slot, LspRequestKind::completion);
    }
    // 打鍵で自動に開いた面から移った engine の補完は、補完の鍵をマクロに積んでいないので、確定する
    // 語を打った本文としてここで積む（#1971・D109）。
    if (triggered_in_engine())
    {
        record_triggered_typed(std::nullopt);
    }
    completion_.reset();
    forget_completion_answer();
    // Vim の INSERT の補完は engine の側も閉じる（#1845・選んでいた語は確定・記録には打った本文と
    // して足す）。開いていなければ何も変えない。
    if (state_.vim().insert_completion != nullptr || state_.vim().completion_offer != nullptr)
    {
        state_ = state_.with_vim(core::vim_completion_settled(state_.vim()));
    }
}

void EditorController::forget_completion_answer()
{
    if (!state_.language_answers().completion.has_value())
    {
        return;
    }
    LanguageAnswers answers = state_.language_answers();
    answers.completion.reset();
    state_ = state_.with_language_answers(std::move(answers));
}

// 面を開ける状態か。通常モードか、Vim の INSERT で打鍵が自動に開く面（triggered・engine の
// 補完が閉じている間・#1962。Vim の手で開く面は engine の Ctrl-n の道 offer_vim_completion）。
// どちらも入力行と面とエクスプローラーの焦点と全面プレビューの外・変換中でない（ADR 0014）・
// 選択が無い。
bool EditorController::completion_startable(bool triggered) const
{
    switch (state_.mode())
    {
    case core::EditMode::vim:
        if (!triggered || state_.vim().mode != core::VimMode::insert ||
            state_.vim().insert_completion != nullptr)
        {
            return false;
        }
        break;
    case core::EditMode::ordinary:
        break;
    }
    const auto &selection = state_.selection();
    // 設定の面が開いている間と、この意図の入口で設定の面を閉じた直後は開かない（面どうしの排他）。
    return !modal_open() && !settings_closed_now_ && !state_.command_input().has_value() &&
           !state_.composition().has_value() && !explorer_focused() &&
           state_.full_preview() == nullptr && selection.anchor == selection.caret;
}

// 開いている面がまだ成り立つか。同じ文書がアクティブで、キャレットが語の頭より前へ行かず、語の
// 頭からキャレットまでが 1 つの接頭辞のまま（語の文字でない文字を打ったら偽）。打ち始めの面は、
// 語を頭まで消したら閉じる（次の 1 字目が新しい語の頭として頼み直す・#2257）。trigger の面と
// 手で開いた面は空の接頭辞のまま保つ。
bool EditorController::completion_holds(const CompletionSession &session) const
{
    const core::Offset caret = state_.selection().caret;
    if (!completion_startable(!session.by_hand) ||
        state_.autosave_ids().at(state_.active_tab()) != session.document ||
        caret < session.origin || caret.value - session.origin.value > typed_limit ||
        (session.word_start && caret == session.origin))
    {
        return false;
    }
    return core::completion_prefix_kept(state_.text().text_range(session.origin, caret));
}

void EditorController::accept(const OpenCompletion &)
{
    close_completion();
    start_completion(CompletionOpening::by_hand, std::nullopt);
}

// 打った文字の後の入口（#1962・#2419）。通常モードの accept(InsertText) と Vim の INSERT の打った
// 文字の両方がここへ来る。順は閉じタグ（ADR 0209 の決定 3・9）→ 言語サーバーの補完の自動の面と
// 引数の情報（#1959・ADR 0191 の決定 6）。`</` の名前を補った打鍵の `/` は言語サーバーへ渡さない。
// 名前の打ち始めの面（ADR 0200 の決定 7・#2257）は、打つ前に面が無く、trigger の面が開かなかった
// ときだけ（trigger が勝つ・面が出ている間は出さない）。
void EditorController::typed_character(std::string_view typed)
{
    if (completed_closing_tag(typed))
    {
        return;
    }
    // `triggerCharacters` の照合は「言語サーバーが起きている」の真偽の後ろ（ADR 0190 の決定 10）。
    if (language_servers_.awake != 0 &&
        active_language_server().phase == LanguageServerPhase::running)
    {
        const bool shown = completion_.has_value();
        open_triggered_completion(typed);
        if (!shown && !completion_.has_value())
        {
            open_word_start_completion(typed);
        }
        // 引数の情報は補完と並べてこの枝の後ろ（open_triggered_completion の中には足さない）。
        settle_typed_signature(typed);
    }
}

// `triggerCharacters` の 1 つを打ち終えたら開く（決定 5・Vim の INSERT は #1962 の追補）。呼ぶのは
// 言語サーバーが running のときだけ（打鍵の道の分岐はその真偽の後ろ・決定 10）。typed は今打った
// 文字。
void EditorController::open_triggered_completion(std::string_view typed)
{
    if (typed.empty() || !completion_startable(true))
    {
        return;
    }
    const core::Offset caret = state_.selection().caret;
    for (const std::string &trigger : active_language_server().abilities.trigger_characters)
    {
        if (trigger.empty() || !trigger.ends_with(typed) || caret.value < trigger.size())
        {
            continue;
        }
        const core::Offset from{caret.value - trigger.size()};
        if (state_.text().text_range(from, caret) == trigger)
        {
            close_completion();
            start_completion(CompletionOpening::trigger, trigger);
            return;
        }
    }
}

// 面を持ち続けるか。出す行があるか答えを待っていて、打ち始めの面が答えを待たずに打った語と同じ
// 綴りの 1 つだけになっていない（#2257）。同じ綴りかは面の状態 spelled に置き、開く所と意図の出口
// （settle_completion）の 2 か所だけが決める（鍵と描画の問い shows は置いた値を読むだけ）。出し直し
// を待つ間の同じ綴りの 1 つは隠して持つ。
bool EditorController::lives(CompletionSession &session) const
{
    session.spelled = spelled_out(session);
    return alive(session) && (session.awaiting || !session.spelled);
}

// 面を描いて鍵を受けるか。出す行があり、engine の外の打ち始めの面が同じ綴りの 1 つだけを隠して
// いない（出し直しの答えを待つ間・#2257 の独立レビューの m3）。Ctrl-n で engine へ移った面
// （by_hand）は隠さない（2 回目のレビューの m1）。隠している間の鍵と描画は面が無いときと同じ。
bool EditorController::shows(const CompletionSession &session) noexcept
{
    return has_rows(session) && (session.by_hand || !session.spelled);
}

// キャレットの直前の語の頭（席 W の接頭辞の決め方 completion_prefix_start の 1 本）。キャレットの
// 手前の窓（typed_limit バイト）だけを読み、本文の語は集めない。
core::Offset EditorController::completion_word_start() const
{
    const core::Offset caret = state_.selection().caret;
    const std::size_t from = caret.value - std::min(caret.value, typed_limit);
    const std::string window = state_.text().text_range(core::Offset{from}, caret);
    const std::size_t skipped = from > 0 ? core::leading_continuations(window) : 0;
    const std::string_view content = std::string_view{window}.substr(skipped);
    return core::Offset{from + skipped + core::completion_prefix_start(content, content.size())};
}

// 面を開く 1 か所。手で開いた面（LSP の候補 ＋ 本文の語・語をすぐ出す）と、自動の面（trigger と
// 名前の打ち始め・LSP の候補だけ・本文の語を集めず語の表も作らない・#1844 の R3 / R4 の決め）。語の
// 頭はどれも席 W の接頭辞の始まり（trigger が語の文字のサーバーでも、確定は語の頭から置き換える・
// M1）。出す行も待つ答えも無ければ開かず、手で開いたときだけ 1 行知らせる。
void EditorController::start_completion(CompletionOpening opening,
                                        std::optional<std::string_view> trigger)
{
    const bool by_hand = opening == CompletionOpening::by_hand;
    if (!completion_startable(!by_hand))
    {
        return;
    }
    // 補完の面と hover の札は同時に出さない（ADR 0190 の決定 5・6）。面を開くときに札を消す。
    drop_hover();
    const core::Offset caret = state_.selection().caret;
    CompletionSession session{.id = ++completion_sessions_,
                              .document = state_.autosave_ids().at(state_.active_tab()),
                              .origin = completion_word_start(),
                              .by_hand = by_hand,
                              .caret = caret,
                              .revision = state_.history().revision()};
    session.triggered = !by_hand;
    session.word_start = opening == CompletionOpening::word_start;
    // 自分で登録するスニペットは面を最初に開くときに 1 回読む（ADR 0205 の決定 5）。
    request_user_snippets();
    offer_user_snippets(session);
    if (by_hand)
    {
        core::CompletionList list = insert_completion(core::CompletionDirection::forward);
        session.origin = list.prefix.begin;
        session.words = std::move(list.candidates);
        session.words_collected = true;
    }
    session.awaiting = request_completion(session.id, trigger);
    std::string typed = state_.text().text_range(session.origin, caret);
    arrange(session, typed);
    session.requested = std::move(typed);
    if (lives(session))
    {
        completion_ = std::move(session);
    }
    else if (by_hand)
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_completion_none));
    }
}

// 意図の出口の 1 か所（apply）。面が成り立たなくなっていれば閉じ、届いた答えを列に足し、本文か
// キャレットが動いていれば絞り直す。出す行も待つ答えも無くなったら閉じる（手で開いた面が答えを
// 待っていて、届いた答えにも候補が無かったときだけ 1 行知らせる）。面が無ければ欄を 1 つ読むだけで
// 抜ける。
void EditorController::settle_completion()
{
    if (!completion_.has_value())
    {
        return;
    }
    CompletionSession &session = completion_.value();
    // Vim の手で開いた面は engine が持つ。打鍵で自動に開いた面（#1962）は engine の外で、通常
    // モードと同じに絞り直す。
    if (state_.mode() == core::EditMode::vim && session.by_hand)
    {
        settle_vim_completion(session);
        return;
    }
    if (!completion_holds(session))
    {
        close_completion();
        return;
    }
    const bool answered = take_completion_answer(session);
    // 言語サーバーが止まったら、もう答えは届かない（待っているだけの面はここで閉じる）。
    if (active_language_server().phase != LanguageServerPhase::running)
    {
        session.awaiting = false;
    }
    if (session.caret != state_.selection().caret ||
        session.revision != state_.history().revision())
    {
        refresh_completion(session);
    }
    if (lives(session))
    {
        return;
    }
    const bool unanswered = answered && session.by_hand;
    close_completion();
    if (unanswered)
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_completion_none));
    }
}

// 打った後の絞り直し（決定 1・5）。持っている列を接頭辞で絞るだけで、本文を走らず、列も作り
// 直さない。最後の答えが `isIncomplete` のときだけ、古い要求を取り消して LSP の要求を出し直す
// （本文の語は面を開いたときの列を使い回す・届くまでは手元の候補を絞って見せる・#1844 の R2）。
void EditorController::refresh_completion(CompletionSession &session)
{
    const core::Offset caret = state_.selection().caret;
    session.caret = caret;
    session.revision = state_.history().revision();
    std::string typed = state_.text().text_range(session.origin, caret);
    narrow(session, typed);
    if (session.incomplete)
    {
        session.awaiting = request_completion(session.id);
        session.incomplete = session.awaiting;
        session.requested = std::move(typed);
    }
}

// 届いた補完の答え（段 A が状態に置いた 1 つ）を状態から消し、面の通し番号と文書が合えば面の列に
// 足す（決定 1・5）。足したら真。面が無いときの答えには触れない（面を閉じるときに消してある）。
bool EditorController::take_completion_answer(CompletionSession &session)
{
    const auto &held = state_.language_answers().completion;
    if (!held.has_value())
    {
        return false;
    }
    const LanguageCompletion answer = held.value();
    forget_completion_answer();
    if (answer.session != session.id || answer.document != session.document)
    {
        return false;
    }
    // Vim の手で開いた面（#1845）は engine の列に足す。
    if (state_.mode() == core::EditMode::vim && session.by_hand)
    {
        merge_vim_completion_answer(session, answer.list);
        return true;
    }
    merge_completion_answer(session, answer.list);
    return true;
}

// LSP の候補を入れ替えて並べ直す。使う人が選ぶ行を動かしていれば選んでいる候補を保ち、動かして
// いなければ先頭（LSP の最初の候補）を選ぶ。本文の語は面を開いたときの列のまま（自動の面は空）。
void EditorController::merge_completion_answer(CompletionSession &session,
                                               const core::LspCompletionList &list) const
{
    const std::string typed = state_.text().text_range(session.origin, state_.selection().caret);
    const std::optional<core::CompletionEntry> chosen =
        session.stepped && has_rows(session)
            ? std::optional{session.entries.at(session.shown.at(session.selected))}
            : std::nullopt;
    session.server = server_entries(list);
    session.incomplete = list.incomplete;
    session.awaiting = false;
    arrange(session, typed);
    if (chosen.has_value())
    {
        reselect(session, chosen.value());
    }
}

void EditorController::accept(const StepCompletion &intent)
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return;
    }
    // Vim の engine の補完は engine が選ぶ（#2024）。engine の外の自動の面は通常モードと同じに選ぶ
    // だけ（本文を変えない・録画に積まない）。
    if (state_.mode() == core::EditMode::vim && state_.vim().insert_completion != nullptr)
    {
        step_engine_completion(intent.step);
        return;
    }
    auto &session = completion_.value();
    session.selected = awaits_choice(session)
                           ? first_choice(session.shown.size(), intent.step)
                           : stepped_row(session.selected, session.shown.size(), intent.step);
    session.first = window_first(session.first, session.selected);
    session.stepped = true;
}

// 面のホイール（#1844 の R1）。窓だけを送り、選んでいる行は見えなくなったら窓の端へ寄せる。
void EditorController::accept(const ScrollCompletion &intent)
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return;
    }
    auto &session = completion_.value();
    session.first = scrolled_first(session.first, session.shown.size(), intent.lines);
    // Vim の面の選んでいる行は engine が正（本文に入っている語）なので、窓だけを送る（#1845）。まだ
    // 選んでいない自動の面も窓だけを送り、選ばないまま（#1971）。
    if (state_.mode() == core::EditMode::vim || awaits_choice(session))
    {
        return;
    }
    const std::size_t last =
        std::min(session.first + core::completion_face_rows, session.shown.size()) - 1;
    session.selected = std::clamp(session.selected, session.first, last);
}

// row 番目の候補を確定したときの編集（置き換える範囲と入れる平文）。
std::pair<core::OffsetRange, std::string>
EditorController::completion_edit(const CompletionSession &session, std::size_t row) const
{
    const core::CompletionEntry &entry = session.entries.at(session.shown.at(row));
    return {completion_range(session.origin, entry),
            inserted_text(entry.insert, core::newline_of(state_.line_ending()))};
}

// key で確定する候補の確定が本文を変えるか（面が見えていなければ偽）。窓が Enter と Tab を面へ
// 送るかを決める安い読みで、変えないなら窓は面を閉じて鍵を本文へ通す（打った語と同じ綴りだけが
// 残っているときに Enter が空振りしない・#1844 の L1）。自動で開いてまだ選んでいない面の Enter は
// 確定しない（改行を通す）、Tab は先頭の候補で確定する（#1971）。
bool EditorController::completion_commits(CompletionCommitKey key) const
{
    // 記号を含む省略記法の後の Tab を Emmet へ回す設定（`features=emmetfirst`・D177 の (2)・
    // #2366）。既定は面の確定（D110）。
    if (!completion_.has_value() || !shows(completion_.value()) ||
        (key == CompletionCommitKey::tab && emmet_comes_first()))
    {
        return false;
    }
    switch (key)
    {
    case CompletionCommitKey::enter:
        if (awaits_choice(completion_.value()))
        {
            return false;
        }
        break;
    case CompletionCommitKey::tab:
    {
        // Tab の行はゴーストと同じ 1 本（ADR 0200 の決定 1）。
        const auto row = completion_tab_row();
        const auto edit = row.has_value() ? completion_tab_edit(row.value()) : std::nullopt;
        return edit.has_value() &&
               commit_changes_text(
                   completion_.value().entries.at(completion_.value().shown.at(row.value())),
                   core::VimBlockEdit{edit.value().first, edit.value().second},
                   state_.text().text_range(edit.value().first.begin, edit.value().first.end) ==
                       edit.value().second);
    }
    }
    const CompletionSession &session = completion_.value();
    const auto [range, text] = completion_edit(session, session.selected);
    return commit_changes_text(session.entries.at(session.shown.at(session.selected)),
                               core::VimBlockEdit{range, text},
                               state_.text().text_range(range.begin, range.end) == text);
}

// 確定（決定 5）。本文に入れるのは replace の 1 か所の 1 編集（undo の 1 単位）で、面は先に閉じる
// （出口の絞り直しに掛けない）。入れる平文が今の本文と同じなら編集を積まない。row があればその
// 候補（面の行のクリック）、無ければ選んでいる候補。
void EditorController::accept(const ChooseCompletion &intent)
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return;
    }
    if (state_.mode() == core::EditMode::vim)
    {
        choose_vim_completion(intent.row);
        return;
    }
    const auto &session = completion_.value();
    // 行の名指しが無い確定（窓の Enter と Tab）は Tab の行の 1 本（completion_tab_row）から引く。
    const auto row = intent.row.has_value() ? intent.row : completion_tab_row();
    if (!row.has_value() || row.value() >= session.shown.size())
    {
        return;
    }
    const auto [range, text] = completion_edit(session, row.value());
    // 自分で登録するスニペットは変数の値つきで読み直して入れる（ADR 0205 の決定 6・7）。
    if (chose_user_snippet(session, row.value(), range))
    {
        return;
    }
    // スニペットの候補は穴埋めで入れ（#2258・スイッチがオフなら今までどおりの平文）、追加の編集は
    // 一緒に当てる（#2266）。追加の編集を resolve で引く候補は先に引く（#2270）。面は先に閉じるので
    // 候補は写して持つ。
    const core::CompletionEntry entry =
        resolved_entry(session.entries.at(session.shown.at(row.value())));
    close_completion();
    commit_completion_entry(range, text, entry);
}

void EditorController::accept(const CloseCompletion &)
{
    close_completion();
}

// 確定で置き換える範囲（決定 5）。`textEdit` の範囲がキャレットの行の中に在って始まりがキャレット
// より前ならその始まりから、そうでなければ語の頭から、キャレットまで。範囲は要求を出した版の位置
// だが、面が開いている間の編集は語の頭より後ろだけなので、始まりは今の本文でも同じ所を指す。
// 終わりはキャレット（`InsertReplaceEdit` の insert の形・打ち足した分も置き換える）。
core::OffsetRange EditorController::completion_range(core::Offset origin,
                                                     const core::CompletionEntry &entry) const
{
    const core::Offset caret = state_.selection().caret;
    const core::OffsetRange prefix{origin, caret};
    if (!entry.range.has_value())
    {
        return prefix;
    }
    const auto placed = core::lsp_range_to_offsets(state_.text(), entry.range.value(),
                                                   active_language_server().encoding);
    const auto line_of = [this](core::Offset at)
    { return state_.text().position_of(at).line.value; };
    if (!placed.has_value() || caret < placed.value().begin ||
        line_of(placed.value().begin) != line_of(caret) ||
        line_of(placed.value().end) != line_of(caret))
    {
        return prefix;
    }
    return core::OffsetRange{placed.value().begin, caret};
}

// ---------------------------------------------------------------- Vim の INSERT の補完（#1845）

namespace
{
// engine に置く候補の写し。面の行（shown の順）と同じ順で、どの語も語の頭からキャレットまでと
// 置き換える本文。
[[nodiscard]] std::shared_ptr<const std::vector<std::string>>
vim_words(const CompletionSession &session)
{
    auto words = std::make_shared<std::vector<std::string>>();
    words->reserve(session.shown.size());
    for (const std::size_t position : session.shown)
    {
        words->push_back(session.entries.at(position).insert);
    }
    return words;
}

// Vim の面の候補の列。LSP の候補が先、本文の語が後で、入れる本文が LSP の候補と同じ語は落とす
// （選んでいる語の綴りは必ず列に残る）。全部の行を出す（絞るのは engine の外で済んでいる）。
// 字を消す・置き換える追加の編集（後置の補完の類）を持つ候補は engine の列に入れない。選んで打ち
// 続ける暗の確定では追加の編集を当てないので、受け手が残った壊れた本文になる（#2266 のレビュー
// m4）。挿入だけ（import）の候補は残し、暗の確定では当てない（限界）。自動で開いた面の行を確定する
// ために移すとき（committing）は外さない（すぐ確定するので暗の確定は起きない・面の行と位置を揃える・
// #2269）。
void arrange_vim(CompletionSession &session, bool committing)
{
    if (!committing)
    {
        std::erase_if(session.server, [](const core::CompletionEntry &entry)
                      { return core::edits_remove_text(entry.additional_edits); });
    }
    std::vector<core::CompletionCandidate> words;
    for (const core::CompletionCandidate &word : session.words)
    {
        if (std::ranges::none_of(session.server, [&word](const core::CompletionEntry &entry)
                                 { return entry.insert == word.word; }))
        {
            words.push_back(word);
        }
    }
    session.entries = session.server;
    for (core::CompletionEntry &entry : core::completion_entries({}, {}, words))
    {
        session.entries.push_back(std::move(entry));
    }
    session.shown.resize(session.entries.size());
    for (std::size_t position = 0; position < session.shown.size(); ++position)
    {
        session.shown.at(position) = position;
    }
    session.detailed = std::ranges::any_of(session.entries, [](const core::CompletionEntry &entry)
                                           { return !entry.detail.empty(); });
}
} // namespace

// 補完を始める鍵（閉じているときの Ctrl-n / Ctrl-p・engine の vim_starts_completion が決める）の
// 直前に、候補の列を鍵の向きで作って engine に置く（ADR 0169 の決定 3・ADR 0051 の `"+` の写しと
// 同じ形）。本文の語は席 W の insert_completion の順で、LSP の候補は答えが届いてから列の先頭側に
// 足す（決定 5）。変換中は始めない（ADR 0014）。出す語も待つ答えも無ければ写しを置かず、engine は
// 何もしない（Vim の「Pattern not found」）。
void EditorController::offer_vim_completion(const core::VimKey &key)
{
    const auto direction = core::vim_starts_completion(state_.vim(), key);
    // 設定の面が開いている間と、この意図の入口で設定の面を閉じた直後は始めない（面どうしの排他・
    // completion_startable と同じ読み）。
    if (!direction.has_value() || state_.composition().has_value() || modal_open() ||
        settings_closed_now_)
    {
        return;
    }
    // 打鍵で自動に開いた面が出ていれば、その候補から選ぶ（#1962）。答えを待っているだけの自動の
    // 面は取り消して本文の語の補完を開く（下の道）。
    if (completion_.has_value() && !completion_.value().by_hand && shows(completion_.value()) &&
        offer_auto_vim_completion())
    {
        return;
    }
    close_completion();
    // 補完の面と hover の札は同時に出さない（ADR 0190 の決定 5・6）。
    drop_hover();
    const core::Offset caret = state_.selection().caret;
    core::CompletionList list = insert_completion(direction.value());
    CompletionSession session{.id = ++completion_sessions_,
                              .document = state_.autosave_ids().at(state_.active_tab()),
                              .origin = list.prefix.begin,
                              .by_hand = true,
                              .caret = caret,
                              .revision = state_.history().revision()};
    session.words = std::move(list.candidates);
    session.words_collected = true;
    session.awaiting = request_completion(session.id, std::nullopt);
    arrange_vim(session, false);
    if (!alive(session))
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_completion_none));
        return;
    }
    state_ = state_.with_vim(core::vim_completion_offered(
        state_.vim(), core::VimCompletionOffer{vim_words(session), session.origin}));
    completion_ = std::move(session);
}

// Vim の鍵の後に、engine の補完の状態を面に写す（選んでいる行は engine が正）。engine の補完が
// 閉じていれば面も閉じる。通常モードの面には触れない（Vim の鍵の道は Vim のモードでだけ通る）。
void EditorController::follow_vim_completion()
{
    const auto &engine = state_.vim().insert_completion;
    if (engine == nullptr || !completion_.has_value())
    {
        // 打鍵で自動に開いた面（#1962）は engine の外なので、鍵の後も閉じない（成り立つかは
        // 出口の settle_completion が決める）。
        if (engine == nullptr && completion_.has_value() && !completion_.value().by_hand)
        {
            return;
        }
        close_completion();
        return;
    }
    CompletionSession &session = completion_.value();
    session.selected = engine->selected;
    if (session.selected < session.shown.size())
    {
        session.first = window_first(session.first, session.selected);
    }
    session.caret = state_.selection().caret;
    session.revision = state_.history().revision();
}

// Vim の面の行のクリック（ADR 0190 の決定 5）。クリックした候補を入れて確定する 1 歩を engine に
// 流す（鍵と同じ写しの道・INSERT の undo の 1 単位の中）。行の名指しが無い確定（Vim のモードでは
// 窓が送らない）は選んでいる語のまま閉じる。打鍵で自動に開いた面（engine の外）の行は、Ctrl-n で
// engine の補完へ移してから同じ 1 歩で確定する（#1971）。
void EditorController::choose_vim_completion(std::optional<std::size_t> row)
{
    if (row.has_value() && state_.vim().insert_completion != nullptr)
    {
        chosen_vim_row(row.value(), std::nullopt);
    }
    else if (row.has_value() && completion_.has_value() && !completion_.value().by_hand)
    {
        static_cast<void>(choose_auto_vim_row(row.value()));
        return;
    }
    close_completion();
}

// engine の補完の index 番目の候補で確定する 1 歩（面の行のクリック・#1845）。打鍵で自動に開いた面
// から移った補完なら、確定で入る語を先にマクロの録画へ打った本文として積む（#1971）。追加の編集を
// resolve で引く候補は、engine がその語を本文に入れる前に頼む（#2270・段 R2）。届く編集は頼んだ時の
// 本文の位置で、engine の歩が変えるのは語の頭から後ろだけ（語の頭より前の位置はそのまま・本体より
// 後ろの編集は Vim の INSERT では当てない）。choose_auto_vim_row が頼み済みの行（resolved）は、同じ
// 項目の JSON の候補にだけ届いた編集を移す。頼み済みの候補は resolve_item を外し、begin_vim_snippet
// で 2 度は頼まない。
void EditorController::chosen_vim_row(std::size_t index,
                                      const std::optional<core::CompletionEntry> &resolved)
{
    if (triggered_in_engine())
    {
        record_triggered_typed(index);
    }
    auto snippet = vim_snippet_choice(index);
    if (snippet.has_value())
    {
        core::CompletionEntry &entry = snippet.value().second;
        if (!resolved.has_value())
        {
            entry = vim_resolved_entry(std::move(entry));
        }
        else if (entry.additional_edits.empty() &&
                 entry.resolve_item == resolved.value().resolve_item)
        {
            entry.additional_edits = resolved.value().additional_edits;
        }
        entry.resolve_item = nullptr;
    }
    static_cast<void>(stepped_vim(VimStepSource{CompletionChoice{index}}));
    begin_vim_snippet(snippet);
}

// 自動で開いた面の index 番目の行で確定する（#1971）。面の候補を Ctrl-n で engine の補完へ移し
// （offer_auto_vim_completion と同じ道・鍵はマクロに積まない）、engine の列の中の同じ候補を確定の
// 1 歩で入れる。engine の語に直せない行（textEdit の範囲が直せない候補）なら面を閉じるだけで偽
// （確定の鍵を呑まず Vim へ渡す・#2269）。移す間は字を消す追加の編集を持つ候補も engine の列に
// 残す（auto_row_committing_・面の行と engine の列の位置を揃える・#2269）。
bool EditorController::choose_auto_vim_row(std::size_t index)
{
    const auto rows = auto_vim_rows();
    // 追加の編集が当たらない所（矩形の INSERT・録画中・再生の中）では、字を消す・置き換える追加の
    // 編集を持つ行も確定できない行（本体だけが入ると `x.!x` の壊れた本文・録画は打った字で積むので
    // 再生でも同じ）。挿入だけ（import）の行は確定する（矩形では当てず、録画中は当てる・#2269 の
    // レビュー m1）。
    const core::VimState &vim = state_.vim();
    const bool lands = !vim.block_insert.has_value() && !vim.macro_recording.has_value() &&
                       !replay_depth_.has_value();
    const std::optional<core::CompletionEntry> row =
        index < rows.size() ? rows.at(index) : std::nullopt;
    if (!row.has_value() || (!lands && core::edits_remove_text(row.value().additional_edits)))
    {
        close_completion();
        return false;
    }
    const auto position = static_cast<std::size_t>(std::count_if(
        rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(index),
        [](const std::optional<core::CompletionEntry> &row) { return row.has_value(); }));
    // 追加の編集を resolve で引く行は、Ctrl-n が語を本文に入れる前に頼む（#2270・段 R2）。
    const std::optional<core::CompletionEntry> resolved = vim_resolved_entry(row.value());
    {
        const ScopedValue<bool> committing{auto_row_committing_, true};
        static_cast<void>(deliver_vim_key(core::VimKey{core::VimSpecialKey::control_n}));
    }
    const bool moved = triggered_in_engine();
    if (moved)
    {
        chosen_vim_row(position, resolved);
    }
    close_completion();
    return moved;
}

bool EditorController::triggered_in_engine() const noexcept
{
    return completion_.has_value() && completion_.value().triggered &&
           completion_.value().by_hand && state_.vim().insert_completion != nullptr;
}

bool EditorController::triggered_completion_key(const core::VimKey &key) const noexcept
{
    if (!completion_.has_value() || !completion_.value().triggered || !completion_.value().by_hand)
    {
        return false;
    }
    const core::VimState &vim = state_.vim();
    return vim.insert_completion != nullptr ? !core::vim_completion_ends(vim, key)
                                            : core::vim_starts_completion(vim, key).has_value();
}

void EditorController::record_triggered_typed(std::optional<std::size_t> index)
{
    if (replay_depth_.has_value() || !state_.vim().macro_recording.has_value())
    {
        return;
    }
    const std::vector<core::VimKey> typed = core::vim_completion_typed(state_.vim(), index);
    if (typed.empty())
    {
        return;
    }
    core::VimState vim = state_.vim();
    core::vim_macro_typed(vim, typed);
    state_ = state_.with_vim(std::move(vim));
}

// 自動で開いた面の Enter と Tab（#1971・施主の決め 2026-11-23）。`map` の左辺を待っている間は確定
// せず、今までどおり表を引く。engine の補完へ移った面は、選んでいる候補があれば Enter も Tab も
// その候補で確定し（Ctrl-y と同じ・Vim に渡さない）、元の接頭辞を選んでいれば Tab だけが先頭の候補
// で確定する。engine の外の面（まだ選んでいない）は Tab だけが先頭の候補で確定する。
bool EditorController::triggered_confirm_took(const core::VimKey &key)
{
    const bool tab = is_tab(key);
    if ((!tab && !is_special(key, core::VimSpecialKey::enter)) ||
        !state_.key_map_pending().empty() || !completion_.has_value() ||
        !completion_.value().triggered)
    {
        return false;
    }
    if (triggered_in_engine())
    {
        return engine_confirm_took(tab);
    }
    if (completion_.value().by_hand || !shows(completion_.value()))
    {
        return false;
    }
    // Tab は completion_tab_row の行（選んでいればその行・選んでいなければ直せるいちばん上・
    // ADR 0200 の決定 1）。↑↓ で選んでいれば（#2024）、Enter もその行で確定する。
    if (tab)
    {
        return auto_tab_took();
    }
    if (completion_.value().stepped)
    {
        return choose_auto_vim_row(completion_.value().selected);
    }
    return false;
}

// engine の補完へ移った面の Enter と Tab。選んでいる候補があればそれで確定し、元の接頭辞を選んで
// いれば Tab だけが先頭の候補で確定する。選んでいる候補が元の接頭辞と同じ綴りなら確定は本文を変え
// ないので、鍵を Vim に渡す（改行・Tab が空振りしない・通常モードの #1844 の L1 と同じ考え）。
bool EditorController::engine_confirm_took(bool tab)
{
    const auto &engine = *state_.vim().insert_completion;
    if (engine.selected < engine.words->size())
    {
        // 同じ綴りでも、追加の編集が当たる候補は確定で本文が変わる（#2266 のレビュー m2・再レビュー
        // m2: 本体は語の頭からの候補の字で、当たるかは当てる道と同じ landing_edit_plan で読む）。
        const auto entry_changes = [this, &engine](const core::CompletionEntry &entry)
        {
            const core::OffsetRange word{engine.begin,
                                         core::Offset{engine.begin.value + entry.insert.size()}};
            return commit_changes_text(entry, core::VimBlockEdit{word, entry.insert}, true);
        };
        const bool changes =
            engine.words->at(engine.selected) != engine.original ||
            (completion_.has_value() && engine.selected < completion_.value().shown.size() &&
             entry_changes(
                 completion_.value().entries.at(completion_.value().shown.at(engine.selected))));
        if (!changes)
        {
            return false;
        }
        // 選んだ語はもう本文に入っている（Ctrl-n の歩）。resolve は begin_vim_snippet が確定の
        // 確かめの後に頼む（#2270・段 R2）。
        const auto snippet = vim_snippet_choice(std::nullopt);
        close_completion();
        begin_vim_snippet(snippet);
        return true;
    }
    if (!tab || engine.words->empty())
    {
        return false;
    }
    chosen_vim_row(0, std::nullopt);
    close_completion();
    return true;
}

// engine の外の面の Ctrl-y と Ctrl-e（面を閉じて真）。↑↓ で選んでいる面の Ctrl-y はその行で確定し、
// ほかは本文を変えずに閉じる（#2024）。
bool EditorController::auto_closing_key_took(core::VimSpecialKey pressed)
{
    if (pressed == core::VimSpecialKey::control_y && completion_.has_value() &&
        completion_.value().stepped)
    {
        static_cast<void>(choose_auto_vim_row(completion_.value().selected));
        return true;
    }
    close_completion();
    return true;
}

// Vim の INSERT の面の ↑↓・PageUp / PageDown（#2024）。engine の補完の中では、↓ は列の向きの鍵
// （Ctrl-n で始めた列は Ctrl-n・Ctrl-p で始めた列は Ctrl-p）・↑ は逆の鍵の 1 歩で、Ctrl-n / Ctrl-p
// を打ったのと同じ道（選ぶたびに本文へ・打鍵で自動に開いた面から移った補完なら録画に積まない）。
// PageDown / PageUp は面の行数ぶん、列の端で止まる（元の接頭辞からの PageDown は先頭の側へ・PageUp
// は動かない）。
void EditorController::step_engine_completion(CompletionStep step)
{
    const auto &engine = *state_.vim().insert_completion;
    const bool forward = engine.direction == core::CompletionDirection::forward;
    const core::VimKey down{forward ? core::VimSpecialKey::control_n
                                    : core::VimSpecialKey::control_p};
    const core::VimKey up{forward ? core::VimSpecialKey::control_p
                                  : core::VimSpecialKey::control_n};
    const std::size_t steps = engine_steps(step, engine.selected, engine.words->size());
    const bool downward = step == CompletionStep::next || step == CompletionStep::page_next;
    for (std::size_t index = 0; index < steps && state_.vim().insert_completion != nullptr; ++index)
    {
        static_cast<void>(deliver_vim_key(downward ? down : up));
    }
}

bool EditorController::completion_takes_arrows() const noexcept
{
    return state_.mode() == core::EditMode::vim && state_.vim().mode == core::VimMode::insert &&
           completion_active() && state_.key_map_pending().empty() &&
           !state_.composition().has_value() && !state_.command_input().has_value();
}

// engine の外の面の Tab。completion_tab_row の行で確定する（無ければ偽・Vim のまま）。
bool EditorController::auto_tab_took()
{
    const auto row = completion_tab_row();
    if (!row.has_value())
    {
        return false;
    }
    return choose_auto_vim_row(row.value());
}

// 意図の出口の Vim の側（settle_completion から）。engine の補完が閉じたか別の文書になっていれば
// 閉じ、届いた答えを列の先頭側に足す。出す行も待つ答えも無くなったら閉じて 1 行知らせる。
void EditorController::settle_vim_completion(CompletionSession &session)
{
    if (state_.vim().insert_completion == nullptr ||
        state_.autosave_ids().at(state_.active_tab()) != session.document)
    {
        close_completion();
        return;
    }
    static_cast<void>(take_completion_answer(session));
    if (active_language_server().phase != LanguageServerPhase::running)
    {
        session.awaiting = false;
    }
    if (!alive(session))
    {
        close_completion();
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_completion_none));
    }
}

// LSP の候補が入れる本文を、語の頭からキャレットまでと置き換える形にしたもの。`textEdit` の
// 範囲が無ければそのまま。範囲は要求を出したときの座標で、語の頭より前の本文は補完の間に変わら
// ないので、LSP の座標のまま比べる。終わりが要求のときのキャレット（語の頭 ＋ 元の接頭辞）で、
// 始まりが語の頭ならそのまま、語の頭より前（同じ行）で入れる本文がその間の本文で始まるなら残り。
// ほかの範囲（終わりがキャレットでない・語の頭より後ろから・別の行）は直せないので空（列に
// 入れない）。改行は engine の形（LF）。
std::optional<std::string>
EditorController::vim_completion_text(const core::LspRange &typed, core::Offset origin,
                                      const core::CompletionEntry &entry) const
{
    std::string text = inserted_text(entry.insert, "\n");
    if (!entry.range.has_value())
    {
        return text;
    }
    const core::LspRange &range = entry.range.value();
    if (range.end != typed.end || range.start.line != typed.start.line ||
        typed.start.character < range.start.character)
    {
        return std::nullopt;
    }
    const auto begin =
        core::lsp_offset_of(state_.text(), range.start, active_language_server().encoding);
    if (!begin.has_value())
    {
        return std::nullopt;
    }
    const std::string before = state_.text().text_range(begin.value(), origin);
    return text.starts_with(before) ? std::optional{text.substr(before.size())} : std::nullopt;
}

// engine の語に直した候補（vim_completion_text の 1
// 本・範囲は外す）。スニペットの候補は、スイッチが
// オンで録画中でなければ、語を字下げつきの穴埋めの字（改行は engine の形 LF）にして場所を語の中に
// 写す（#2258）。語の頭より前の字（textEdit の範囲の頭）に掛かる場所があれば平文のまま。オフ・
// 録画中は今までどおりの語で、場所を持たない（1 バイトも変えない）。
std::optional<core::CompletionEntry>
EditorController::vim_completion_entry(const core::LspRange &typed, core::Offset origin,
                                       core::CompletionEntry entry) const
{
    auto text = vim_completion_text(typed, origin, entry);
    if (!text.has_value())
    {
        return std::nullopt;
    }
    std::optional<std::vector<core::LspSnippetStop>> stops = std::move(entry.snippet_stops);
    entry.snippet_stops.reset();
    if (snippets_on() && stops.has_value() && !stops.value().empty())
    {
        const std::size_t skipped = inserted_text(entry.insert, "\n").size() - text.value().size();
        const std::string indent = indent_at(origin);
        const std::string step = indent_step();
        core::LspSnippet placed = core::lsp_snippet_placed(
            entry.insert, stops.value(), core::SnippetPlacement{indent, "\n", step});
        if (snippet_skipped(placed, skipped))
        {
            text = std::move(placed.text);
            entry.snippet_stops = std::move(placed.stops);
        }
    }
    entry.insert = std::move(text).value();
    entry.range.reset();
    return entry;
}

// 要求を出したときの「語の頭からキャレットまで」の LSP の範囲。語の頭より前の本文は補完の間に
// 変わらないので語の頭は今の本文から引き、キャレットは語の頭 ＋ 元の接頭辞の長さ（LSP の単位）。
// 答えが届いたときに 1 回だけ作る。元の接頭辞が本文に読めなければ空。
std::optional<core::LspRange> EditorController::vim_completion_span(core::Offset origin,
                                                                    std::string_view original) const
{
    const auto encoding = active_language_server().encoding;
    const auto typed = core::TextBuffer::from_utf8(original);
    if (!typed.has_value())
    {
        return std::nullopt;
    }
    const core::LspPosition head = core::lsp_position_of(state_.text(), origin, encoding);
    const std::size_t units =
        core::lsp_position_of(typed.value(), core::Offset{original.size()}, encoding).character;
    return core::LspRange{head, core::LspPosition{head.line, head.character + units}};
}

// 後から届いた LSP の候補を列の先頭側に足す（ADR 0190 の決定 5）。元の接頭辞に当たり（filter の
// 前方一致）、語の頭から置き換える形に直せる候補だけを入れる。選んでいる語は本文に入っているので
// 動かさず、engine が新しい列の中の同じ綴りを選び直す（vim_completion_reoffered）。
void EditorController::merge_vim_completion_answer(CompletionSession &session,
                                                   const core::LspCompletionList &list)
{
    session.awaiting = false;
    const auto &engine = state_.vim().insert_completion;
    if (engine == nullptr)
    {
        return;
    }
    const auto typed = vim_completion_span(session.origin, engine->original);
    if (!typed.has_value())
    {
        return;
    }
    const std::vector<core::CompletionEntry> answered = server_entries(list);
    std::vector<core::CompletionEntry> server;
    for (const std::size_t position : core::completion_prefix_matches(answered, engine->original))
    {
        auto entry = vim_completion_entry(typed.value(), session.origin, answered.at(position));
        if (entry.has_value())
        {
            server.push_back(std::move(entry).value());
        }
    }
    if (server.empty())
    {
        return;
    }
    session.server = std::move(server);
    arrange_vim(session, false);
    state_ = state_.with_vim(core::vim_completion_reoffered(state_.vim(), vim_words(session)));
    follow_vim_completion();
}

// ------------------------------------------------- Vim の INSERT で打鍵が自動に開く面（#1962）

// 言語サーバーが起きている窓か、打ったときの粒（ADR 0192 の追補・#1979）か
// タイプライターの音（ADR 0211）がオンの窓か、閉じタグが
// 働き得る文書（#2429）で打った Vim の鍵（ADR 0190
// の追補・#1962）。打った鍵の入口（accept(VimKeyPress)）だけが呼ぶので、再生（`.`
// `@`）・:normal!（press_vim_keys）・IME の確定（type_as_vim_keys）の鍵はここを通らない。`map` の右
// 辺は鍵の出どころで見分ける（watched_vim_key）。engine の歩は変えない。
void EditorController::typed_vim_key_with_language(const core::VimKey &key, bool emmet_leader)
{
    // 粒だけがオンで言語サーバーが起きていない窓は自動の面の鍵を読まない（粒がオフのときと同じ道・
    // #1988 のレビュー L2）。
    // 自動で開いた面の Enter と Tab の確定は `map` の表より先（#1971）。
    if (language_servers_.awake != 0 &&
        (triggered_confirm_took(key) || auto_vim_completion_took(key)))
    {
        return;
    }
    // 穴埋めの Tab と Esc は面の確定の後・`map` の表の前（#2258）。まだ触っていない場所の既定の
    // 字は、鍵が engine に届く deliver_vim_key で消す（`map` の待ちでは消さない）。自分で登録する
    // スニペットの prefix ＋ Tab は穴埋めの後（ADR 0205 の決定 8）。Emmet の `Ctrl+Y ,` の `,` は
    // その後（ADR 0201 の 2026-12-17 の追補 4）。
    if (snippet_vim_key_took(key) || vim_snippet_prefix_took(key) ||
        vim_emmet_took(key, emmet_leader))
    {
        return;
    }
    // 印は鍵を流す前の状態で決め、流した後に立てる（engine は面の無い Ctrl-y で何もしない）。
    const bool emmet_leads = vim_emmet_leads(key);
    // engine の補完（Ctrl-n）の Ctrl-y の確定がスニペットの候補なら、確定の後に穴埋めを始める。
    const auto snippet = is_special(key, core::VimSpecialKey::control_y)
                             ? vim_snippet_choice(std::nullopt)
                             : std::nullopt;
    // 言語サーバーが running でなく粒もオフで閉じタグも働かないなら見張らない（1 文字ごとに文字列を
    // 作らない）。
    const bool language = active_language_server().phase == LanguageServerPhase::running;
    const bool closing = closing_tag_watched();
    {
        const ScopedValue<bool> watch{typed_watch_, language || closing || typing_watched_};
        const ScopedValue<bool> snippet_watch{snippet_watch_, snippet_.has_value()};
        typed_insert_.reset();
        typed_sound_.reset();
        static_cast<void>(typed_vim_key(key));
    }
    cue_vim_sound();
    emmet_leader_ = emmet_leads;
    typed_vim_character(language, closing);
    // resolve は begin_vim_snippet が確定の確かめの後に頼む（語は Ctrl-n の歩でもう本文に入って
    // いる・#2270・段 R2）。
    if (snippet.has_value() && state_.vim().insert_completion == nullptr)
    {
        begin_vim_snippet(snippet);
    }
}

// engine に流す鍵の 1 つ（deliver_vim_key の頭・typed_watch_ の間だけ）。打った文字として
// 数えるのは、出どころが typed（map の右辺の単位は typed_unit が mapped にする・KeyMapEmit の
// mapped）で再生の中でなく、流す前の engine が INSERT で 1 鍵の引数（Ctrl-r のレジスタ）を
// 待っていない文字の鍵だけ（INSERT の Ctrl-v は字を待たず、次の字はただの字・ADR 0035 の決定
// 9）。左辺の待ちの後に一度に流れた鍵 （`inoremap jk <Esc>` の `j.`）も、最後に流した `.`
// を、それを流す前のキャレットで数える。 タイプライターの音（ADR 0211）は同じ条件で、Enter
// と消しの鍵も見る。
void EditorController::watched_vim_key(const core::VimKey &key)
{
    typed_insert_.reset();
    typed_sound_.reset();
    const core::VimState &vim = state_.vim();
    if (unit_source_ != core::VimKeySource::typed || replay_depth_.has_value() ||
        state_.command_input().has_value() || state_.mode() != core::EditMode::vim ||
        vim.mode != core::VimMode::insert || vim.input_wait.has_value())
    {
        return;
    }
    typed_sound_ = watched_vim_sound(key);
    if (const auto *character = std::get_if<core::VimCharacter>(&key); character != nullptr)
    {
        typed_insert_ = std::pair{*character, state_.selection().caret};
    }
}

bool EditorController::auto_vim_completion_took(const core::VimKey &key)
{
    // engine の補完へ移った面の鍵は engine の道（triggered_step_vim・#1971）。
    if (!completion_.has_value() || completion_.value().by_hand)
    {
        return false;
    }
    const auto *special = std::get_if<core::VimSpecialKey>(&key);
    if (special == nullptr)
    {
        return false;
    }
    const core::VimSpecialKey pressed = *special;
    // 何も選んでいない面の Ctrl-y（確定）と Ctrl-e（取り消し）は、本文を変えずに面を閉じる。↑↓ で
    // 選んでいる面の Ctrl-y はその行で確定する（#2024）。答えを待っているだけ（面がまだ出ていない）
    // なら Vim のまま。
    if (pressed == core::VimSpecialKey::control_y || pressed == core::VimSpecialKey::control_e)
    {
        return shows(completion_.value()) && auto_closing_key_took(pressed);
    }
    if (pressed != core::VimSpecialKey::escape && pressed != core::VimSpecialKey::backspace &&
        pressed != core::VimSpecialKey::control_n && pressed != core::VimSpecialKey::control_p)
    {
        close_completion();
    }
    return false;
}

namespace
{
// character の UTF-8 が、流す前のキャレット before の直後から今のキャレットまでにそのまま入って
// いれば、その UTF-8（typed_vim_character の確かめ）。
[[nodiscard]] std::optional<std::string>
landed_character(const EditorState &state, core::VimCharacter character, core::Offset before)
{
    std::string typed;
    core::append_utf8(typed, character.code);
    const core::Offset caret = state.selection().caret;
    if (caret.value != before.value + typed.size() ||
        state.text().text_range(before, caret) != typed)
    {
        return std::nullopt;
    }
    return typed;
}
} // namespace

// 鍵の後も INSERT で、最後に流した打った文字が流す前のキャレットの直後にそのまま入ったときだけ（1
// 文字で抜ける鍵・貼り付け・1 鍵の引数で入った文字は渡さない）。粒がオンなら打鍵の通し番号を進め
// （#1979）、language（鍵を流す前に言語サーバーが running だった）か、閉じタグが働き得る文書で字が
// `>` か `/` なら typed_character へ渡す（閉じタグ → 言語サーバーの順・#2429）。閉じタグだけで
// 見張っている文書のほかの字は、本文を読まずにここで終わる（採用案 §5 の速さ）。
void EditorController::typed_vim_character(bool language, bool closing)
{
    if (!typed_insert_.has_value())
    {
        return;
    }
    const auto [character, before] = typed_insert_.value();
    typed_insert_.reset();
    const bool tag = closing && (character.code == U'>' || character.code == U'/');
    if (state_.mode() != core::EditMode::vim || state_.vim().mode != core::VimMode::insert ||
        (!language && !tag && !state_.settings().caret_sparks))
    {
        return;
    }
    const auto landed = landed_character(state_, character, before);
    if (!landed.has_value())
    {
        return;
    }
    const std::string &typed = landed.value();
    if (state_.settings().caret_sparks)
    {
        ++typed_serial_;
    }
    if (language || tag)
    {
        typed_character(typed);
    }
}

// 自動の面の候補を engine の写しにする（ADR 0169 の形へ移る）。写すのは面に出ている LSP の候補
// （今の接頭辞で絞った列）だけで、要求は出し直さず、待っている要求と届いていた答えは捨てる。以後の
// 面は engine が持つので手で開いた面として扱う（by_hand を立てる）。engine の語に直すのは手で開いた
// 面と同じ vim_completion_text の 1 本で、比べる範囲は最後の要求を出したときの接頭辞（requested）。
bool EditorController::offer_auto_vim_completion()
{
    if (!completion_.has_value())
    {
        return false;
    }
    CompletionSession &session = completion_.value();
    std::vector<core::CompletionEntry> server;
    for (std::optional<core::CompletionEntry> &row : auto_vim_rows())
    {
        // engine の列に入れない候補（arrange_vim と同じ読み・#2266 のレビュー m4）。行を確定する
        // ために移すときは外さない（#2269）。
        if (row.has_value() &&
            (auto_row_committing_ || !core::edits_remove_text(row.value().additional_edits)))
        {
            server.push_back(std::move(row).value());
        }
    }
    if (server.empty())
    {
        return false;
    }
    for (const LanguageServerSlot slot : language_server_slots)
    {
        cancel_lsp_requests(slot, LspRequestKind::completion);
    }
    forget_completion_answer();
    session.server = std::move(server);
    session.by_hand = true;
    session.awaiting = false;
    session.incomplete = false;
    arrange_vim(session, auto_row_committing_);
    state_ = state_.with_vim(core::vim_completion_offered(
        state_.vim(), core::VimCompletionOffer{vim_words(session), session.origin}));
    return true;
}

// 自動で開いた面の行（shown の順）ごとに、engine の語に直した候補。直すのは手で開いた面と同じ
// vim_completion_text の 1 本で、比べる範囲は最後の要求を出したときの接頭辞（requested）。
std::vector<std::optional<core::CompletionEntry>> EditorController::auto_vim_rows() const
{
    std::vector<std::optional<core::CompletionEntry>> rows;
    if (!completion_.has_value())
    {
        return rows;
    }
    const CompletionSession &session = completion_.value();
    const auto typed = auto_vim_span(session);
    rows.reserve(session.shown.size());
    for (std::size_t index = 0; index < session.shown.size(); ++index)
    {
        rows.push_back(typed.has_value()
                           ? vim_completion_entry(typed.value(), session.origin,
                                                  session.entries.at(session.shown.at(index)))
                           : std::nullopt);
    }
    return rows;
}

std::optional<core::LspRange>
EditorController::auto_vim_span(const CompletionSession &session) const
{
    return vim_completion_span(session.origin, session.requested);
}

std::optional<std::string>
EditorController::auto_vim_text(const std::optional<core::LspRange> &typed,
                                const CompletionSession &session, std::size_t index) const
{
    if (!typed.has_value())
    {
        return std::nullopt;
    }
    return vim_completion_text(typed.value(), session.origin,
                               session.entries.at(session.shown.at(index)));
}

// ------------------------------------------------- Tab で入る候補とゴーストテキスト（#2137）

std::optional<std::size_t> EditorController::completion_tab_row() const
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return std::nullopt;
    }
    const CompletionSession &session = completion_.value();
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return session.selected < session.shown.size() ? std::optional{session.selected}
                                                       : std::nullopt;
    case core::EditMode::vim:
        break;
    }
    if (session.by_hand || state_.vim().insert_completion != nullptr)
    {
        return std::nullopt;
    }
    return auto_tab_row(session);
}

// Vim の engine の外の自動の面の Tab の行（選んでいればその行・選んでいなければ直せるいちばん上）。
// 語の範囲（auto_vim_span）は行ごとに作らず 1 回だけ作る。
std::optional<std::size_t> EditorController::auto_tab_row(const CompletionSession &session) const
{
    if (session.stepped)
    {
        return session.selected < session.shown.size() ? std::optional{session.selected}
                                                       : std::nullopt;
    }
    const auto typed = auto_vim_span(session);
    for (std::size_t index = 0; index < session.shown.size(); ++index)
    {
        if (auto_vim_text(typed, session, index).has_value())
        {
            return index;
        }
    }
    return std::nullopt;
}

std::optional<std::pair<core::OffsetRange, std::string>>
EditorController::completion_tab_edit(std::size_t row) const
{
    if (!completion_.has_value() || row >= completion_.value().shown.size())
    {
        return std::nullopt;
    }
    const CompletionSession &session = completion_.value();
    switch (state_.mode())
    {
    case core::EditMode::ordinary:
        return completion_edit(session, row);
    case core::EditMode::vim:
        break;
    }
    auto text = auto_vim_text(auto_vim_span(session), session, row);
    if (!text.has_value())
    {
        return std::nullopt;
    }
    return std::pair{core::OffsetRange{session.origin, state_.selection().caret},
                     std::move(text).value()};
}

namespace
{
// キャレットの行が lines に載っていて、巨大な行の窓でないか（ADR 0200 の決定 3・ADR 0140）。
[[nodiscard]] bool plain_caret_line(const EditorFrame &frame, core::LineNumber line)
{
    const auto shown = std::ranges::find_if(frame.lines, [line](const LineView &view)
                                            { return view.number == line; });
    return shown != frame.lines.end() && !shown->window.active;
}
} // namespace

// 出す条件（ADR 0200 の決定 1・3）: 機能がオン・面が見えている・本文の行がある（格子・全面の
// プレビュー・問いの間は lines が空）・変換中でない・Vim なら INSERT で左辺の待ちが無い・
// キャレットが行末・Tab の確定が語の頭より前を置き換えない・字を消す追加の編集を持たない・入る字が
// 打った字で始まる。Tab の行と
// 編集は 1 回ずつ引く。
std::optional<GhostText> EditorController::shown_ghost(const EditorFrame &frame) const
{
    if (!frame.completion.has_value() || !completion_.has_value() ||
        !core::feature_enabled(state_.settings(), core::EditorFeature::ghost_text) ||
        frame.lines.empty() || frame.composition.has_value() ||
        (state_.mode() == core::EditMode::vim &&
         (state_.vim().mode != core::VimMode::insert || !state_.key_map_pending().empty())))
    {
        return std::nullopt;
    }
    const CompletionSession &session = completion_.value();
    const core::Offset caret = state_.selection().caret;
    const core::LineNumber line = state_.text().line_containing(caret);
    const auto row = completion_tab_row();
    if (caret.value != state_.text().line_end(line).value || !plain_caret_line(frame, line) ||
        !row.has_value())
    {
        return std::nullopt;
    }
    // 字を消す・置き換える追加の編集（後置の補完の類）を持つ候補は、確定の結果が打った字の続きに
    // ならないので出さない（#2269）。
    if (core::edits_remove_text(session.entries.at(session.shown.at(row.value())).additional_edits))
    {
        return std::nullopt;
    }
    const auto edit = completion_tab_edit(row.value());
    if (!edit.has_value() || edit.value().first.begin < session.origin ||
        replaces_before_origin(session, row.value(), edit.value().second))
    {
        return std::nullopt;
    }
    auto rest = ghost_remainder(state_.text().text_range(edit.value().first.begin, caret),
                                edit.value().second);
    if (!rest.has_value())
    {
        return std::nullopt;
    }
    return GhostText{line, std::move(rest).value()};
}

// Vim の自動の面の row 番目の候補の `textEdit` が語の頭より前から始まるか（engine の語に直すときに
// 前の本文を外した候補・依頼書の決め: ゴーストを出さない）。inserted は row を engine の語に直した
// 平文（completion_tab_edit の字）。通常モードは偽（範囲の始まりで比べる）。
bool EditorController::replaces_before_origin(const CompletionSession &session, std::size_t row,
                                              std::string_view inserted) const
{
    if (state_.mode() == core::EditMode::ordinary)
    {
        return false;
    }
    const core::CompletionEntry &raw = session.entries.at(session.shown.at(row));
    return raw.range.has_value() && inserted != inserted_text(raw.insert, "\n");
}

std::optional<CompletionView> EditorController::completion_view() const
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return std::nullopt;
    }
    const auto &session = completion_.value();
    const std::size_t count =
        std::min(core::completion_face_rows, session.shown.size() - session.first);
    // 選んでいる行が無い（Vim の補完が元の接頭辞へ戻った 1 歩・#1845、打鍵で自動に開いてまだ選んで
    // いない面・#1962・#1971）ときは rows の外の値。
    const bool unchosen = awaits_choice(session);
    CompletionView view{.session = session.id,
                        .rows = {},
                        .selected = !unchosen && session.selected < session.shown.size()
                                        ? session.selected - session.first
                                        : count,
                        .first = session.first,
                        .total = session.shown.size(),
                        .detailed = session.detailed,
                        .origin_column = state_.text().position_of(session.origin).column,
                        .note = nullptr};
    view.rows.reserve(count);
    for (std::size_t index = 0; index < count; ++index)
    {
        const auto &entry = session.entries.at(session.shown.at(session.first + index));
        view.rows.push_back(
            CompletionRowView{entry.label, entry.detail, entry.source, entry.kind,
                              core::completion_label_hits(session.narrowed, entry.label)});
    }
    if (view.selected < count)
    {
        const auto &chosen = session.entries.at(session.shown.at(session.selected));
        view.note = completion_note_.has_value() && same_note_source(completion_note_.value().first,
                                                                     chosen, note_detail(chosen))
                        ? completion_note_.value().second
                        : nullptr;
    }
    return view;
}

const core::CompletionEntry *EditorController::chosen_completion_entry() const
{
    if (!completion_.has_value() || !shows(completion_.value()))
    {
        return nullptr;
    }
    const auto &session = completion_.value();
    return !awaits_choice(session) && session.selected < session.shown.size()
               ? &session.entries.at(session.shown.at(session.selected))
               : nullptr;
}

// 選んでいる行が変わったとき（面が開いた最初の行を含む）だけ、その 1 件の説明の欄を整えて覚える
// （答えの全件を整えない・#2337）。同じ候補・同じ言語なら覚えた物を使う。表示言語や文書の言語が
// 変われば覚えを捨てて整え直す（追加の 1 行と画像の代わりの文は今の言語で作る）。
void EditorController::settle_completion_note()
{
    const core::CompletionEntry *chosen = chosen_completion_entry();
    if (chosen == nullptr)
    {
        return;
    }
    const std::pair languages{walked_language(state_), state_.display_language()};
    if (completion_note_.has_value() && languages == completion_note_languages_ &&
        same_note_source(completion_note_.value().first, *chosen, note_detail(*chosen)))
    {
        return;
    }
    // 説明の欄の元は候補の写しで、`detail` だけ説明の resolve の答えで補う（#2347・候補の列には
    // 書かない）。
    core::CompletionEntry source = *chosen;
    source.detail = std::string{note_detail(*chosen)};
    completion_note_languages_ = languages;
    auto text = core::completion_note_text(source, languages.first, languages.second);
    completion_note_ = std::pair{std::move(source), std::move(text)};
    ++completion_notes_made_;
}
} // namespace nenenib::application
