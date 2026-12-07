// エクスプローラーの面の鍵の段 1（#2119・ADR 0162 の 2026-12-07 の追補・施主決定 D130）。gg G・
// Home End・PageUp PageDown・`/` `?` で名前を探す入力行・n N。鍵 → 動作は ExplorerKeyKind の
// 1 本（accept(ExplorerKey) の switch）で、ここはその写し先。入力行は CommandInput の SearchLine
// の 1 値（InputLinePrompt::explorer_forward / explorer_backward）で、見た目は Vim の `/` `?`
// と同じ 入力行。探すのは見えている行の名前だけ（閉じたフォルダの中は見ない・D130 の (3)）。
#include "EditorController.hpp"

#include "EditorControllerDetail.hpp"
#include "ExplorerState.hpp"
#include "InputLinePrompt.hpp"
#include "SearchLine.hpp"
#include "UiMessage.hpp"
#include "VimSearchDirection.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace nenenib::application
{
// g の 1 打目の印を読んで消す（立っていれば真）。立っていなければ状態に触れない。
bool EditorController::take_explorer_g()
{
    if (!state_.explorer().g_pending)
    {
        return false;
    }
    ExplorerState explorer = state_.explorer();
    explorer.g_pending = false;
    state_ = state_.with_explorer(std::move(explorer));
    return true;
}

// g の 2 打目（pending）なら先頭の行へ。1 打目なら印を立てる（Vim の engine の待ちは使わない）。
void EditorController::press_explorer_g(bool pending)
{
    if (pending)
    {
        jump_explorer_edge(false);
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.g_pending = true;
    state_ = state_.with_explorer(std::move(explorer));
}

// 先頭（gg・Home）か末尾（G・End）の行を選ぶ。行の無い面では何もしない。
void EditorController::jump_explorer_edge(bool last)
{
    const std::size_t rows = state_.explorer().tree.visible_rows().size();
    if (rows == 0)
    {
        return;
    }
    select_explorer_row(last ? rows - 1 : 0);
}

// PageUp / PageDown。先頭と選択を面の行数ずつ送る（端で止まる）。選択が無ければ先頭の行を選ぶ
// （j k と同じ）。
void EditorController::page_explorer(bool down)
{
    ExplorerState explorer = state_.explorer();
    const std::size_t rows = explorer.tree.visible_rows().size();
    if (rows == 0)
    {
        return;
    }
    if (!explorer.selected.has_value())
    {
        select_explorer_row(0);
        return;
    }
    const std::size_t page = explorer_page();
    const std::size_t last_first = rows > page ? rows - page : 0;
    const std::size_t row = explorer.selected.value();
    const std::size_t first = explorer.first_visible;
    explorer.first_visible =
        down ? std::min(first + page, last_first) : first - std::min(first, page);
    state_ = state_.with_explorer(std::move(explorer));
    select_explorer_row(down ? std::min(row + page, rows - 1) : row - std::min(row, page));
}

// `/` `?`。開いたときの選択と先頭を覚えてから入力行を開く（打っている間に動かした選択を Esc で
// 戻す先）。
void EditorController::open_explorer_search(core::VimSearchDirection direction)
{
    ExplorerState explorer = state_.explorer();
    explorer.search_origin = explorer.selected;
    explorer.search_origin_path =
        detail::explorer_path_at(explorer.tree, explorer.tree.visible_rows(), explorer.selected);
    explorer.search_origin_first = explorer.first_visible;
    state_ = state_.with_explorer(std::move(explorer));
    state_ = state_.with_command_input(core::SearchLine::opened_explorer(direction));
}

// 入力行が変わるたび（update_search_preview の 1 か所から）。本文の incsearch と同じ設定
// （`:set incsearch`）で、開いたときの行から当たりへ選択を動かす。当たりが無ければ開いたときの行。
void EditorController::preview_explorer_search()
{
    const auto &input = state_.command_input();
    const auto *line = input.has_value() ? std::get_if<core::SearchLine>(&input.value()) : nullptr;
    if (line == nullptr || !core::explorer_search_prompt(line->prompt()) || !state_.vim().incsearch)
    {
        return;
    }
    const std::string pattern(line->text());
    const auto direction = line->direction();
    restore_explorer_origin();
    const auto found =
        state_.explorer().tree.searched_row(pattern, state_.explorer().selected, direction);
    if (found.has_value())
    {
        select_explorer_row(found.value());
    }
}

// 開いたときの選択と先頭へ戻す（取消・確定・打っている間の当たりの起点）。選択は経路で引き直す
// （入力行の間に裏でフォルダが届いて行がずれても同じ項目へ戻る・selected と同じ名指し・レビューの
// m1）。経路が無い（「…」の行）か見えなくなったときだけ開いたときの行の番号を範囲へ寄せて使う。
void EditorController::restore_explorer_origin()
{
    ExplorerState explorer = state_.explorer();
    const auto rows = explorer.tree.visible_rows();
    const std::size_t page = explorer_page();
    explorer.first_visible =
        std::min(explorer.search_origin_first, rows.size() > page ? rows.size() - page : 0);
    std::optional<std::size_t> row =
        explorer.search_origin_path.has_value()
            ? detail::explorer_row_of(explorer.tree, rows, explorer.search_origin_path.value())
            : std::nullopt;
    if (!row.has_value() && explorer.search_origin.has_value() && !rows.empty())
    {
        row = std::min(explorer.search_origin.value(), rows.size() - 1);
    }
    explorer.selected.reset();
    state_ = state_.with_explorer(std::move(explorer));
    if (row.has_value())
    {
        select_explorer_row(row.value());
    }
}

// Enter。開いたときの行から探して当たりを選ぶ（当たりが無ければ動かず 1 行知らせて鳴らす・入力行の
// 確定の失敗は鳴らす ADR 0153 の決定 1 と同じ）。空の Enter は前の語を新しい向きで探す（Vim の
// `/<CR>`）。前の語も無ければ閉じるだけ。語と向きは当たりが無くても覚える（`n` `N` が読む）。
void EditorController::submit_explorer_search(const core::SearchLine &line)
{
    std::string pattern(line.text());
    const auto direction = line.direction();
    close_command_input();
    restore_explorer_origin();
    if (pattern.empty())
    {
        pattern = state_.explorer().searched;
    }
    if (!state_.settings().explorer || pattern.empty())
    {
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.searched = pattern;
    explorer.searched_direction = direction;
    state_ = state_.with_explorer(std::move(explorer));
    if (!found_explorer_row(pattern, direction))
    {
        reject(detail::named_line(core::UiMessage::explorer_search_not_found,
                                  state_.display_language(), pattern, {}));
    }
}

// n（reverse は偽）・N（真）。最後に確定した語を、今の選択の次から同じ向き（N
// は逆）へ探す。当たりが 無ければ動かず 1 行知らせる（鍵なので鳴らさない・本文の `n`
// と同じ）。語が無ければ何もしない。
void EditorController::repeat_explorer_search(bool reverse)
{
    const ExplorerState &explorer = state_.explorer();
    if (explorer.searched.empty())
    {
        return;
    }
    const std::string pattern = explorer.searched;
    const auto direction =
        reverse ? core::opposite(explorer.searched_direction) : explorer.searched_direction;
    if (!found_explorer_row(pattern, direction))
    {
        state_ = state_.with_command_message(detail::named_line(
            core::UiMessage::explorer_search_not_found, state_.display_language(), pattern, {}));
    }
}

// 今の選択の次から探し、当たりがあれば選んで真。
bool EditorController::found_explorer_row(const std::string &pattern,
                                          core::VimSearchDirection direction)
{
    const auto found =
        state_.explorer().tree.searched_row(pattern, state_.explorer().selected, direction);
    if (!found.has_value())
    {
        return false;
    }
    select_explorer_row(found.value());
    return true;
}
} // namespace nenenib::application
