// 名前の打ち始めで補完の面を開く（ADR 0200 の決定 7・8・段 2・#2257）。入口は typed_character の
// 1 本（CLAUDE.md §2 の「打った文字の入口」）で、ここは呼ばれた後の照合だけを持つ: スイッチ・IME
// の確定・語の頭（core::quick_suggest_reached）・コメントと文字列の中（字句器の役割・
// 構文の色の表と同じ判定）。面の形と鍵は trigger の自動の面と同じ（start_completion の 1 か所）。
#include "EditorController.hpp"

#include "AsciiCase.hpp"
#include "AutosaveId.hpp"
#include "ColorSpan.hpp"
#include "Column.hpp"
#include "CompletionOpening.hpp"
#include "CompletionSession.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "GiantLineWindow.hpp"
#include "Language.hpp"
#include "LexState.hpp"
#include "Lexer.hpp"
#include "LineNumber.hpp"
#include "MarkupPlace.hpp"
#include "MarkupTagScan.hpp"
#include "Offset.hpp"
#include "PaneSide.hpp"
#include "QuickSuggest.hpp"
#include "SyntaxLines.hpp"
#include "SyntaxStateCache.hpp"
#include "Utf8.hpp"
#include "VimBlockEdit.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::application
{
void EditorController::open_word_start_completion(std::string_view typed)
{
    core::EditorFeature feature = core::EditorFeature::quick_suggest;
    switch (state_.mode())
    {
    case core::EditMode::vim:
        feature = core::EditorFeature::quick_suggest_vim;
        break;
    case core::EditMode::ordinary:
        break;
    }
    // 補完の能力の無いサーバーでは窓も字句器も読まない（要求を出せないので開かない）。
    if (typed_by_ime_ || !core::feature_enabled(state_.settings(), feature) ||
        !active_language_server().abilities.completion || !completion_startable(true))
    {
        return;
    }
    // 語の頭はキャレットの手前の小さな窓だけで決める（語や行の全体を写さない）。
    const core::Offset caret = state_.selection().caret;
    const std::size_t from = caret.value - std::min(caret.value, core::quick_suggest_window);
    const std::string window = state_.text().text_range(core::Offset{from}, caret);
    const std::size_t skipped = from > 0 ? core::leading_continuations(window) : 0;
    if (!core::quick_suggest_reached(std::string_view{window}.substr(skipped), from == 0, typed) ||
        quiet_for_suggest(core::Offset{caret.value - typed.size()}))
    {
        return;
    }
    start_completion(CompletionOpening::word_start, std::nullopt);
}

// 行頭の字句の状態は、操作中の枠の構文の覚え（見えている最初の行の行頭）の写しから続けて歩く（打つ
// 行は見えているので、歩くのは見えている行の数まで・覚えが使えなければ字句器の遡りの行数まで）。
// 覚えそのものは書き換えない（frame の遡りの始まりを動かさない）。字句器の無い言語と巨大な行は
// 値なし。
std::optional<core::LexState> EditorController::line_lex_begin(core::Language language,
                                                               core::LineNumber line) const
{
    const core::TextBuffer &text = state_.text();
    if (!core::has_lexer(language) || giant_line_index(text, line) != nullptr)
    {
        return std::nullopt;
    }
    const std::optional<SyntaxStateCache> &kept =
        state_.split().active_side == core::PaneSide::first ? first_syntax_ : second_syntax_;
    std::optional<SyntaxStateCache> borrowed =
        kept.has_value() ? std::optional{SyntaxStateCache{kept.value().tab, kept.value().language,
                                                          kept.value().line, kept.value().state}}
                         : std::nullopt;
    std::size_t lexed = 0;
    const SyntaxStateCache key{state_.autosave_ids().at(state_.active_tab()), language, line,
                               core::LexState{}};
    return syntax_begin(text, key, borrowed, lexed).value_or(core::LexState{});
}

// 歩いた後のキャレットの行だけを字句器へ通し、打った字の桁の区間の役割を見る。
bool EditorController::quiet_for_suggest(core::Offset at) const
{
    const core::Language language = walked_language(state_);
    const core::TextBuffer &text = state_.text();
    const core::LineNumber line = text.line_containing(at);
    const auto begin = line_lex_begin(language, line);
    if (!begin.has_value())
    {
        return false;
    }
    const core::Offset start = text.line_start(line);
    const std::string body = text.text_range(start, text.line_end(line));
    const std::string_view before =
        std::string_view{body}.substr(0, std::min(body.size(), at.value - start.value));
    const core::Column column{core::code_point_count(before) + 1};
    return core::quick_suggest_quiet(core::lex_line(language, begin.value(), body).spans, column);
}

// Tab の Emmet が読むキャレットの所の字句の場所（#2366・ADR 0201 の 2026-12-18 の追補 3・閉じタグ
// と共用の名前・#2128 の段 2）。行頭からキャレットまでを字句器へ 1 回通した後の状態で、コメント・
// `<script>` `<style>` の中身と CDATA・PHP のコードを見分ける（core::markup_place）。属性の値と
// 開きタグの中は core の emmet_tab_claim が遡りで見る。呼ぶのは安い断り（スイッチ・言語・選択・
// 巨大な行・記法が無い）の後だけ。
core::MarkupPlace EditorController::markup_place() const
{
    if (state_.language() == core::Language::vue || state_.language() == core::Language::svelte)
    {
        return markup_section_place();
    }
    const core::Language language = walked_language(state_);
    const core::TextBuffer &text = state_.text();
    const core::Offset caret = state_.selection().caret;
    const core::LineNumber line = text.line_containing(caret);
    const auto begin = line_lex_begin(language, line);
    if (!begin.has_value())
    {
        return core::MarkupPlace::text;
    }
    ++markup_place_lexes_;
    const std::string head = text.text_range(text.line_start(line), caret);
    return core::markup_place(language, begin.value(), head);
}

// Vue・Svelte の文書のキャレットの所（#2321 の段 2f）。2 つの言語には字句器が無いので、キャレットの
// 行の頭から上へ 1 行ずつ、最後の区画のタグ（core::markup_section_mark）を探す。`<script>`
// `<style>` の中は embedded、それ以外（テンプレートとマークアップ）は text。Tab
// の時だけ、安い断りの 後に呼ぶ。
core::MarkupPlace EditorController::markup_section_place() const
{
    const core::TextBuffer &text = state_.text();
    const core::Offset caret = state_.selection().caret;
    core::LineNumber line = text.line_containing(caret);
    std::string head = text.text_range(text.line_start(line), caret);
    while (true)
    {
        const auto mark = core::markup_section_mark(head);
        if (mark.has_value())
        {
            return mark.value();
        }
        if (line.value <= 1)
        {
            return core::MarkupPlace::text;
        }
        line = core::LineNumber{line.value - 1};
        head = text.line_text(line);
    }
}

// 前方一致の行（core::completion_matches が列の頭に並べる）が 1 つだけで、それが打った名前と同じ
// 綴りか。あいまいな行（#2328）は数えない（名前を打ち切ったら閉じる・#2257 の決定 5）。
bool EditorController::spelled_out(const CompletionSession &session) const
{
    if (!session.word_start || session.by_hand || session.shown.empty())
    {
        return false;
    }
    const std::string typed = state_.text().text_range(session.origin, state_.selection().caret);
    const auto prefixed = [&session, &typed](std::size_t row)
    {
        return core::ascii_prefix_ignoring_case(session.entries.at(session.shown.at(row)).filter,
                                                typed);
    };
    if (!prefixed(0) || (session.shown.size() > 1 && prefixed(1)))
    {
        return false;
    }
    const auto [range, text] = completion_edit(session, 0);
    return !commit_changes_text(session.entries.at(session.shown.at(0)),
                                core::VimBlockEdit{range, text},
                                state_.text().text_range(range.begin, range.end) == text);
}
} // namespace nenenib::application
