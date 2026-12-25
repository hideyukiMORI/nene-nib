#include "VimStepDetail.hpp"

#include "LiteralPattern.hpp"
#include "VimAction.hpp"
#include "VimMarkEdits.hpp"
#include "VimMatchRequest.hpp"
#include "VimMotionRange.hpp"
#include "VimNumberedRule.hpp"
#include "VimSearchLanding.hpp"
#include "VimSearchObject.hpp"
#include "VimSearchObjectRequest.hpp"
#include "VimSearchOffset.hpp"
#include "VimSmartcase.hpp"
#include "VimTypedLanding.hpp"
#include "VimTypedPlace.hpp"
#include "VimTypedRequest.hpp"
#include "VimTypedSearch.hpp"
#include "VimWordMotion.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
using detail::cancelled;
using detail::characters_between;
using detail::combined_count;
using detail::context_marked;
using detail::exclusive_range;
using detail::failed;
using detail::operation_of;
using detail::operator_start;
using detail::opposite;
using detail::performed;
using detail::resolved_count;
using detail::rested_mode;
using detail::search_action;
using detail::search_remembered;
using detail::searched_key;
using detail::view_selecting;
using detail::visual_operator_applied;
using detail::visual_resting;

namespace detail
{
// ---------------------------------------------------------------- 検索（ADR 0032）

// 命令を食べ終わったあとのモード。VISUAL は VISUAL のまま残る（見つからなくても・実測）。
[[nodiscard]] VimMode rested_mode(VimMode mode)
{
    switch (mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        return VimMode::normal;
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return mode;
    }
    std::unreachable();
}

// 直前の検索を書く 1 か所（検索の鍵・`*` `#`・`:s` と `:g`・Ex の番地・#2084）。
// `:nohlsearch` で止めた強調を戻す（Vim の save_re_pat・ADR 0037 の決定 1）。
[[nodiscard]] VimState search_remembered(VimState state, VimSearchSnapshot search)
{
    state.last_search = std::move(search);
    if (state.highlight == VimSearchHighlight::suspended)
    {
        state.highlight = VimSearchHighlight::on;
    }
    return state;
}

// 打ったパターンの検索の値。空は直前のパターンと smartcase の扱い（`*` の後の `/<CR>`・Vim の
// no_scs）と足しを使い直し、無ければ値なし（E35）。
[[nodiscard]] std::optional<VimSearchSnapshot>
typed_search(const std::optional<VimSearchSnapshot> &last, std::string_view pattern,
             VimSearchDirection direction, VimPatternCase letter_case)
{
    if (!pattern.empty())
    {
        return VimSearchSnapshot::from(pattern, direction, letter_case, VimSmartcase::honored);
    }
    if (!last.has_value() || last.value().text().empty())
    {
        return std::nullopt;
    }
    return turned_search(last.value(), direction, letter_case);
}

[[nodiscard]] VimSearchSnapshot turned_search(const VimSearchSnapshot &before,
                                              VimSearchDirection direction,
                                              VimPatternCase letter_case)
{
    // 覚えた字は向きの区切りで逃がしてあるので、向きが変わるときは前向きの形に戻してから写す
    // （`?a\?b` の後の `//` は `a?b` を探す・実測）。
    const std::string text = before.direction() == direction
                                 ? std::string(before.text())
                                 : ex_pattern_toward(ex_forward_search(before), direction);
    return VimSearchSnapshot::from(text, direction, letter_case, before.smartcase())
        .with_offset(before.offset());
}

// 選択だけを selection に替えた view。選択は借用の欄なので、selection は返した view
// より長く生きる。
[[nodiscard]] VimEditorView view_selecting(const VimEditorView &view, const Selection &selection)
{
    // 欄を全部ほどいてから名指しで組むので、VimEditorView に欄が足されるとほどく数が合わずに
    // コンパイルが落ちる（足した欄を黙って既定値にしない・#1617 のレビュー L3）。
    const auto &[text, before, viewport, source, tabs, layout, navigation, row_landing, view_marks,
                 mark_landing, search_case, scroll_margin, autoindent, indent, whichwrap,
                 uncounted_pane_cells, document_limit, capture_limit, empty_text, language,
                 file_name] = view;
    static_cast<void>(before);
    return VimEditorView{.text = text,
                         .selection = selection,
                         .viewport = viewport,
                         .source = source,
                         .tabs = tabs,
                         .layout = layout,
                         .navigation = navigation,
                         .row_landing = row_landing,
                         .marks = view_marks,
                         .mark_landing = mark_landing,
                         .search_case = search_case,
                         .scroll_margin = scroll_margin,
                         .autoindent = autoindent,
                         .indent = indent,
                         .whichwrap = whichwrap,
                         .uncounted_pane_cells = uncounted_pane_cells,
                         .document_limit = document_limit,
                         .capture_limit = capture_limit,
                         .empty_text = empty_text,
                         .language = language,
                         .file_name = file_name};
}
} // namespace detail

namespace
{
// 検索を食べ終わったあとの状態。
[[nodiscard]] VimState search_rested(const VimState &state)
{
    VimState next = vim_resting_from(state, state.unnamed_register);
    next.mode = rested_mode(state.mode);
    return next;
}

[[nodiscard]] VimSearchNotice notice_of(VimSearchNoticeKind kind)
{
    return VimSearchNotice{kind, std::string{}, std::nullopt};
}

// 報せを残して命令を取り消す（見つからない・直前が無い・語が無い・未対応の構文）。
[[nodiscard]] VimStep search_noticed(const VimState &state, VimSearchNotice notice)
{
    return VimStep{search_rested(state), VimNoEffect{}, std::move(notice),
                   VimRepeatFailure::not_found};
}

// 折り返したときだけ出る報せ（wrapscan は既定で有効）。
[[nodiscard]] std::optional<VimSearchNotice> wrap_notice(bool wrapped, VimSearchDirection direction)
{
    if (!wrapped)
    {
        return std::nullopt;
    }
    return notice_of(direction == VimSearchDirection::forward
                         ? VimSearchNoticeKind::wrapped_to_top
                         : VimSearchNoticeKind::wrapped_to_bottom);
}

// 移動としての検索。NORMAL はキャレット、VISUAL は端点を動かす（決定 3）。
[[nodiscard]] VimStep search_moved(const VimState &state, const VimEditorView &view,
                                   Offset destination)
{
    VimState next = search_rested(state);
    next.wanted_column = VimWantedColumn{
        VimColumnWish::at_column,
        detail::landed_column(view.text, state.mode, view.selection.anchor, destination)};
    switch (state.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        return VimStep{std::move(next), VimMoveTo{destination}};
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        return VimStep{std::move(next), VimSelect{Selection{view.selection.anchor, destination}}};
    }
    std::unreachable();
}

// オペレータの後ろの検索は exclusive で、既存の 1 本の規則を通る（決定 3）。
// 範囲が空（回数が自分自身へ折り返した）ときも同じ道を通る（#1344）。Vim の do_pending_operator
// は空の範囲を oap->empty にするだけで（cpo-E が既定で無い）、`d` は op_delete が何も書かずに
// 返り、`c` は INSERT に入り、`y` は空の文字単位を yank する（実測）。1 桁目の `d0` `c0`
// `y0` と同じ規則なので、performed の空の範囲の扱いがそのまま当てはまる。
// 足しに `e` のある検索は inclusive で、後ろの端の文字まで覆う（`d/foo/e`・後ろ向きはキャレットの
// 文字まで・#2469）。空の行で自分へ戻った `e` は、行末への移動と同じ空の範囲（writing_empty）。
[[nodiscard]] VimStep search_operated(const VimState &state, const VimEditorView &view,
                                      const VimTypedPlace &place)
{
    const Offset caret = view.selection.caret;
    const Offset first = operator_start(caret, place.at);
    const Offset last = first == place.at ? caret : place.at;
    VimMotionRange range =
        place.inclusive
            ? writing_empty(characters_between(first, detail::inclusive_end(view.text, last)))
            : exclusive_range(view.text, characters_between(first, last));
    // 検索の移動の削除は 1 行の中でも `"1` へ行く（ADR 0050 の決定 4）。
    range.numbered = VimNumberedRule::always;
    // 後ろ向きで行単位になった y は検索の当たりに着く（Vim の oap->start・#1294）。
    return performed(state, view, first, range);
}

// 検索の鍵は `:nohlsearch` で止めた強調を戻す（ADR 0037 の決定 1）。見つからなくても（E486）、
// 直前のパターンが無くても（E35）戻り、`:set nohlsearch` の off は戻らない（固定 Vim 9.1 の
// `v:hlsearch` で実測）。入力行を開くだけの `/` `?` は確定ではないので通らない。
[[nodiscard]] VimState search_highlighted(VimState state)
{
    if (state.highlight == VimSearchHighlight::suspended)
    {
        state.highlight = VimSearchHighlight::on;
    }
    return state;
}

// 検索が着く位置（Vim の normal_search の最後の check_cursor・#1606）。行の内容の終わり（NUL）の
// 当たり（`/$` `/\>` など幅の無い当たり）は、NORMAL とオペレータ待ちでは最後の文字の上に寄せ、
// その寄せた位置がオペレータの範囲の端になる（exclusive なので `d/$` は最後の文字を残す）。VISUAL
// と INSERT の `Ctrl-o` の命令を待つ間は Vim の check_cursor_col が NUL を許すので寄せない
// （`v/$d` は改行まで・`i<C-o>d/$` は行の全体を消す・実測）。
[[nodiscard]] Offset searched_landing(const VimState &state, const TextBuffer &text, Offset at)
{
    return vim_insert_paused(state) ? at : detail::rested_in(text, at, state.mode);
}

// 行の足しを持つ検索の着地（`/foo/+1` と、その後の `n`・#2084）。足した行の頭で、オペレータの
// 後ろでは行単位になる（Vim の do_search が 2 を返した normal_search の MLINE）。
[[nodiscard]] VimStep offset_landed(const VimState &state, const VimEditorView &view,
                                    Offset destination)
{
    const TextBuffer &text = view.text;
    if (!state.pending.has_value())
    {
        return search_moved(state, view, destination);
    }
    const Offset caret = view.selection.caret;
    const Offset first = operator_start(caret, destination);
    const Offset last = first == destination ? caret : destination;
    VimMotionRange range{OffsetRange{text.line_start(text.line_containing(first)),
                                     text.line_end(text.line_containing(last))},
                         VimRegisterKind::lines};
    range.numbered = VimNumberedRule::always;
    range.restore = first;
    return performed(state, view, first, range);
}

// 足しを当てた位置 place への着地。直前の検索が行の足しを覚えていれば行の頭、ほかは字へ。
[[nodiscard]] VimStep place_landed(const VimState &state, const VimEditorView &view,
                                   VimTypedPlace place)
{
    const bool lines =
        state.last_search.has_value() && state.last_search.value().line_offset().has_value();
    place.at = searched_landing(state, view.text, place.at);
    VimStep step = lines                       ? offset_landed(state, view, place.at)
                   : state.pending.has_value() ? search_operated(state, view, place)
                                               : search_moved(state, view, place.at);
    step.notice = std::move(place.wrapped);
    // 見つかった検索は飛ぶ鍵（Vim の jump-motions・ADR 0152 の決定 4）。
    return context_marked(std::move(step), view);
}

// 解析済みの last_search が正本。問いの起点から回数ぶん探した着地（決定 3・4）。
[[nodiscard]] std::expected<VimTypedPlace, VimSearchNotice>
found_place(const VimState &state, const VimEditorView &view, const VimMatchRequest &request)
{
    if (!state.last_search.has_value())
    {
        return std::unexpected(notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    const auto &remembered = state.last_search.value();
    const auto &parsed = remembered.parsed();
    if (!parsed)
    {
        return std::unexpected(VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                               std::string{}, parsed.error()});
    }
    const auto &offset = remembered.offset();
    const auto found = vim_find_landing(view.text, parsed.value(), request, offset);
    if (!found)
    {
        return std::unexpected(
            VimSearchNotice{found.error(), std::string{remembered.text()}, std::nullopt});
    }
    return VimTypedPlace{found.value().at, found.value().hit,
                         offset.has_value() && offset.value().kind == VimSearchOffsetKind::end,
                         wrap_notice(found.value().wrapped, request.direction)};
}

// 語の検索（`*` `#`）の 1 本。origin は語の先頭で、範囲の端は元のキャレット。
[[nodiscard]] VimStep search_from(const VimState &state, const VimEditorView &view, Offset origin,
                                  VimSearchDirection direction)
{
    auto place = found_place(state, view,
                             VimMatchRequest{view.text.position_of(origin), direction,
                                             resolved_count(state), state.wrapscan});
    return place.has_value() ? place_landed(state, view, std::move(place).value())
                             : search_noticed(state, std::move(place).error());
}
} // namespace

namespace detail
{
// 入力行の Enter（決定 3）。空のパターンは直前を使い直し、無ければ E35。区切りの後ろの足しと `;` の
// 連なりは vim_typed_landing の 1 本が読む（#2469）。
// 見つからない検索も last_search を更新する（次の `n` が同じ失敗を繰り返す・実測）。
[[nodiscard]] VimStep searched_key(const VimState &original, const VimEditorView &view,
                                   const VimSearchPattern &key)
{
    // incsearch の Ctrl-G / Ctrl-T が起点を動かしていればそこから探す。範囲の端は元のキャレット
    // （ADR 0043 の決定 3）。
    const Offset from =
        key.from.has_value() ? view.text.offset_of(key.from.value()) : view.selection.caret;
    VimTypedLanding typed = vim_typed_landing(
        view.text, original.last_search,
        VimTypedRequest{key.pattern, key.direction, view.search_case, from,
                        resolved_count(original), original.wrapscan,
                        key.from.has_value() ? VimMatchOrigin::placed : VimMatchOrigin::inside});
    const VimState state = typed.search.has_value()
                               ? search_remembered(original, std::move(typed.search).value())
                               : search_highlighted(original);
    return typed.place.has_value() ? place_landed(state, view, std::move(typed.place).value())
                                   : search_noticed(state, std::move(typed.place).error());
}
} // namespace detail

namespace
{
// `n` / `N`（決定 3）。覚えた向きのまま、または反対の向きで探す。文字列と向きは変えない（置換の
// パターンを探したら、それが最後の検索のパターンになる・Vim の search_regcomp の
// RE_SEARCH・#2084）。
[[nodiscard]] VimStep repeated_search(const VimState &original, const VimEditorView &view,
                                      VimAction action)
{
    if (!original.last_search.has_value())
    {
        return search_noticed(search_highlighted(original),
                              notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    const VimSearchDirection remembered = original.last_search.value().direction();
    const VimSearchSnapshot search = original.last_search.value().as_search();
    const bool lines = search.line_offset().has_value();
    const VimState state = search_remembered(original, search);
    const VimSearchDirection direction =
        action == VimAction::repeat_search ? remembered : opposite(remembered);
    const Offset caret = view.selection.caret;
    VimMatchRequest request{view.text.position_of(caret), direction, resolved_count(state),
                            state.wrapscan};
    auto place = found_place(state, view, request);
    // 足しで元のキャレットに着いたら、回数を 1 つ増やしてもう 1 度（Vim の nv_next・`/z/e+1` の `n`
    // が 本文の最後の文字に留まらない・#2469）。行の足しと折り返しは数え直さない。
    if (place.has_value() && !place.value().wrapped.has_value() && !lines &&
        searched_landing(state, view.text, place.value().at) == caret)
    {
        ++request.count;
        place = found_place(state, view, request);
    }
    return place.has_value() ? place_landed(state, view, std::move(place).value())
                             : search_noticed(state, std::move(place).error());
}

// `*` / `#` が拾った本文の magic の特殊文字を `\` で escape する（Vim の nv_ident の aux_ptr・
// Issue #961）。逃がし方は通常モードの検索語と同じ literal_pattern の 1 本で、`#` は区切りの
// `?` も逃がす（ADR 0174 の決定 4 と追補）。
[[nodiscard]] std::string escaped_search_text(std::string_view text, VimSearchDirection direction)
{
    return literal_pattern(text, direction);
}

// 外れた `*` / `#` の 1 歩。Vim の nv_ident は探す前にキャレットを語の先頭へ置き（setpcmark の
// 後）、見つからなくてもそこに残る。モードと保留のオペレータに依らない: NORMAL とオペレータ待ちは
// キャレット（オペレータは何もせずに消え、失敗なので再生は打ち切る）、VISUAL は選択の端が動く。
// 'wrapscan' なら語そのものに必ず当たるので、見えるのは `:set nows` の E385 / E384 だけ（#1561・
// FZ1 と #1622 の M2 の実測）。
[[nodiscard]] VimStep word_start_kept(VimStep step, const VimEditorView &view, Offset begin)
{
    switch (step.next.mode)
    {
    case VimMode::normal:
    case VimMode::insert:
        step.effect = VimMoveTo{begin};
        return context_marked(std::move(step), view);
    case VimMode::visual:
    case VimMode::visual_line:
    case VimMode::visual_block:
        step.effect = VimSelect{Selection{view.selection.anchor, begin}};
        return context_marked(std::move(step), view);
    }
    std::unreachable();
}

// `*` / `#`（決定 3 と Issue #961 の追補）。キャレットの下か後ろの語を \<…\> のパターンにし、
// 語が無ければ空白でない文字列を \< \> なしで、同じ経路へ。どちらも無ければ E348。
[[nodiscard]] VimStep word_search(const VimState &original, const VimEditorView &view,
                                  VimAction action)
{
    const VimState state = search_highlighted(original);
    const auto word = vim_word_at(view.text, view.selection.caret);
    const auto found = word.has_value() ? word : vim_string_at(view.text, view.selection.caret);
    if (!found.has_value())
    {
        return search_noticed(state, notice_of(VimSearchNoticeKind::no_word_under_cursor));
    }
    const VimSearchDirection direction = action == VimAction::search_word_forward
                                             ? VimSearchDirection::forward
                                             : VimSearchDirection::backward;
    const std::string text = escaped_search_text(
        view.text.text_range(found.value().begin, found.value().end), direction);
    const VimState remembered = search_remembered(
        state, VimSearchSnapshot::from(word.has_value() ? "\\<" + text + "\\>" : text, direction,
                                       view.search_case, VimSmartcase::ignored));
    // 探し始めるのは語の先頭だが、範囲の端は元のキャレットである（実測）。
    VimStep step = search_from(remembered, view, found.value().begin, direction);
    if (step.failure.has_value())
    {
        return word_start_kept(std::move(step), view, found.value().begin);
    }
    return step;
}

// オペレータ待ちの `gn` `gN`（#1617）。Vim の current_search は当たりを VISUAL として立て、
// do_pending_operator がその VISUAL の範囲にオペレータを効かせる（is_VIsual）。同じ道として、選んだ
// 当たりを文字単位の選択に置いて VISUAL のオペレータの 1 本へ流す。回数は当たりを選ぶのに使い、
// `>` `<` では字下げの回数にもなる（Vim の op_shift の cap->count1・`2>gn` は 2 段・実測）。
// `.` の記録は NORMAL の鍵の列（`cgnX<Esc>`）のままで、再生は次の当たりを選び直す。抜けた選択は
// `gv` と `'<` `'>` が読む前の選択になる（`dgngv` は消した所を選ぶ・実測）。
[[nodiscard]] VimStep object_operated(const VimState &state, const VimEditorView &view,
                                      const Selection &selected)
{
    // `gcgn` は入れていない（ADR 0165 の追補の限界・#2150 のレビュー m4）。VISUAL
    // の道へ流さず、保留の 後ろの知らない鍵と同じく失敗して本文を変えない。
    if (operation_of(state) == VimOperator::comment)
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    VimState visual = state;
    visual.mode = VimMode::visual;
    visual.count = combined_count(state);
    visual.pending = std::nullopt;
    visual.input_wait = std::nullopt;
    VimStep step =
        visual_operator_applied(visual, view_selecting(view, selected), operation_of(state));
    VimMarks marks = step.marks.value_or(*view.marks);
    marks.last_visual =
        VimLastVisual{VimMode::visual, vim_mark_position_of(view.text, selected.anchor),
                      vim_mark_position_of(view.text, selected.caret), std::nullopt};
    step.marks = std::move(marks);
    return step;
}

// `gn` `gN`（#1617・Vim の nv_g_cmd の `n` `N` → current_search）。最後の検索のパターンで当たりを
// 選ぶ 1 本で、NORMAL は文字単位の VISUAL に入り、VISUAL は anchor を残して広げ（行単位と矩形も
// 文字単位になる）、オペレータ待ちはその選択に効かせる。範囲は vim_search_object の 1 本が決める。
// 欲しい列は Vim と同じく動かさない（current_search は curswant を書かない）。
// 検索の強調・ジャンプの列・覚えた向きは変えない（SEARCH_KEEP）。最後の検索が無ければ E35、
// 当たりが無ければ報せを出さずに失敗し、オペレータは消えて VISUAL は選択のまま残る（clearopbeep）。
[[nodiscard]] VimStep matched_object(const VimState &state, const VimEditorView &view,
                                     VimAction action)
{
    if (!state.last_search.has_value())
    {
        return search_noticed(state, notice_of(VimSearchNoticeKind::no_previous_pattern));
    }
    const auto &parsed = state.last_search.value().parsed();
    if (!parsed)
    {
        return search_noticed(state, VimSearchNotice{VimSearchNoticeKind::unsupported_pattern,
                                                     std::string{}, parsed.error()});
    }
    const bool visual = is_visual_mode(state.mode);
    const VimSearchObjectRequest request{
        visual ? view.selection : collapsed_at(view.selection.caret),
        visual ? VimSearchObjectFrom::selection : VimSearchObjectFrom::caret,
        action == VimAction::select_next_match ? VimSearchDirection::forward
                                               : VimSearchDirection::backward,
        resolved_count(state), state.wrapscan};
    const auto selected = vim_search_object(view.text, parsed.value(), request);
    if (!selected.has_value())
    {
        return VimStep{search_rested(state), VimNoEffect{}, std::nullopt,
                       VimRepeatFailure::not_found};
    }
    if (state.pending.has_value())
    {
        return object_operated(state, view, selected.value());
    }
    VimState next = visual_resting(state, VimMode::visual);
    next.wanted_column = state.wanted_column;
    return VimStep{std::move(next), VimSelect{selected.value()}};
}

// 検索の入力行を開く（決定 2）。VimState は変えないので保留・回数・記録はそのまま残る。
[[nodiscard]] VimStep opened_search(const VimState &state, VimSearchDirection direction)
{
    return VimStep{state, VimOpenSearch{direction}};
}
} // namespace

namespace detail
{
[[nodiscard]] VimStep search_action(const VimState &state, const VimEditorView &view,
                                    VimAction action)
{
    if (action == VimAction::open_search_forward)
    {
        return opened_search(state, VimSearchDirection::forward);
    }
    if (action == VimAction::open_search_backward)
    {
        return opened_search(state, VimSearchDirection::backward);
    }
    if (action == VimAction::repeat_search || action == VimAction::repeat_search_opposite)
    {
        return repeated_search(state, view, action);
    }
    if (action == VimAction::select_next_match || action == VimAction::select_previous_match)
    {
        return matched_object(state, view, action);
    }
    return word_search(state, view, action);
}
} // namespace detail
} // namespace nenenib::core
