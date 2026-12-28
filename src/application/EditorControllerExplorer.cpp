#include "EditorController.hpp"

#include "DiskState.hpp"
#include "Document.hpp"
#include "DocumentView.hpp"
#include "EditorControllerDetail.hpp"
#include "ExplorerAction.hpp"
#include "ExplorerEntry.hpp"
#include "ExplorerFolder.hpp"
#include "ExplorerLayout.hpp"
#include "ExplorerMark.hpp"
#include "ExplorerNode.hpp"
#include "ExplorerResizing.hpp"
#include "ExplorerRow.hpp"
#include "ExplorerRowView.hpp"
#include "ExplorerState.hpp"
#include "ExplorerStep.hpp"
#include "ExplorerTree.hpp"
#include "ExplorerView.hpp"
#include "ExplorerWidth.hpp"
#include "FileFolder.hpp"
#include "FilePath.hpp"
#include "FolderBatch.hpp"
#include "FolderEntry.hpp"
#include "FolderListingKind.hpp"
#include "FolderProgress.hpp"
#include "FolderRequest.hpp"
#include "HoverExplorer.hpp"
#include "OpenedAs.hpp"
#include "RefreshExplorer.hpp"
#include "ResizeExplorer.hpp"
#include "SaveDocument.hpp"
#include "SaveState.hpp"
#include "UiMessage.hpp"
#include "WindowActivated.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
constexpr std::string_view root_prefix = "root=";

// 面の見えている行の先頭の上限（行の数 rows と面の行数 page から）。
[[nodiscard]] std::size_t last_first(std::size_t rows, std::size_t page) noexcept
{
    return rows > page ? rows - page : 0;
}

// 選択を行の範囲へ寄せ、先頭を上限へ寄せる（選択を見える所へは送らない・裏で届いた行と
// ホイールの道）。
[[nodiscard]] ExplorerState clamped(ExplorerState explorer, std::size_t rows, std::size_t page)
{
    if (rows == 0)
    {
        explorer.selected = std::nullopt;
        explorer.first_visible = 0;
        return explorer;
    }
    if (explorer.selected.has_value())
    {
        explorer.selected = std::min(explorer.selected.value(), rows - 1);
    }
    explorer.first_visible = std::min(explorer.first_visible, last_first(rows, page));
    return explorer;
}

// clamped の後に、選択が面の見えている行に入るよう先頭を送る（鍵とクリックの道）。
[[nodiscard]] ExplorerState followed(ExplorerState explorer, std::size_t rows, std::size_t page)
{
    explorer = clamped(std::move(explorer), rows, page);
    if (!explorer.selected.has_value())
    {
        return explorer;
    }
    const std::size_t selected = explorer.selected.value();
    if (selected < explorer.first_visible)
    {
        explorer.first_visible = selected;
    }
    else if (selected >= explorer.first_visible + page)
    {
        explorer.first_visible = selected - page + 1;
    }
    return explorer;
}

// j k の 1 歩。選択が無ければ先頭の行。端では止まる。
[[nodiscard]] std::size_t stepped(std::optional<std::size_t> selected, std::size_t rows,
                                  bool down) noexcept
{
    if (!selected.has_value())
    {
        return 0;
    }
    const std::size_t row = selected.value();
    if (down)
    {
        return std::min(row + 1, rows - 1);
    }
    return row == 0 ? 0 : row - 1;
}

[[nodiscard]] std::string shown_name(const core::FilePath &folder)
{
    const std::string_view name = folder.file_name();
    return std::string(name.empty() ? folder.text() : name);
}

// `/` は下へ、`?` は上へ（#2119）。
[[nodiscard]] core::VimSearchDirection explorer_search_direction(ExplorerKeyKind key) noexcept
{
    return key == ExplorerKeyKind::slash ? core::VimSearchDirection::forward
                                         : core::VimSearchDirection::backward;
}
} // namespace

namespace detail
{
// 行 row の節の経路（「…」の行と範囲の外は値なし）。節の番号は前の行に子が届くと変わるので、
// 行をまたいで同じ節を指すときは経路で覚える。
std::optional<core::FilePath> explorer_path_at(const core::ExplorerTree &tree,
                                               std::span<const core::ExplorerRow> rows,
                                               std::optional<std::size_t> row)
{
    if (!row.has_value() || row.value() >= rows.size() || rows[row.value()].more)
    {
        return std::nullopt;
    }
    return tree.path_of(rows[row.value()].node);
}

// 経路 path の節の行。見えていなければ値なし。
std::optional<std::size_t> explorer_row_of(const core::ExplorerTree &tree,
                                           std::span<const core::ExplorerRow> rows,
                                           const core::FilePath &path)
{
    const auto node = tree.node_of(path);
    if (!node.has_value())
    {
        return std::nullopt;
    }
    const auto found = std::ranges::find_if(rows, [&](const core::ExplorerRow &row)
                                            { return !row.more && row.node == node.value(); });
    if (found == rows.end())
    {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - rows.begin());
}
} // namespace detail

// ---------------------------------------------------------------- エクスプローラー（ADR 0162）

// D66 の規則（決定 4）。出す・消すは設定 explorer を書く（Ex の `set explorer` と同じ
// persist_settings の 1 本・焦点だけのときは書かない）。消したときの焦点は sync_explorer が外す。
void EditorController::accept(const ToggleExplorer &)
{
    // Zen の間は隠れた木へ焦点を移さず、設定も書かない（ADR 0208 の決定 3）。
    if (zen_ == core::ZenMode::on)
    {
        return;
    }
    auto settings = state_.settings();
    if (!settings.explorer)
    {
        settings.explorer = true;
        if (persist_settings(std::move(settings)))
        {
            focus_explorer(true);
        }
        return;
    }
    if (state_.explorer().focused)
    {
        settings.explorer = false;
        static_cast<void>(persist_settings(std::move(settings)));
        return;
    }
    focus_explorer(true);
}

// 面の鍵（決定 4）。j / k / ↓ / ↑ は選ぶ、l / → はフォルダを開く、Enter はフォルダを開くか
// ファイルを開いて本文へ焦点を戻す、h / ← は閉じる（閉じていれば親へ）、Esc は焦点だけ戻す。
// ルートの無い面では行が無いので、Esc のほかは何も動かさない。段 1 の鍵（#2119・2026-12-07 の
// 追補）: gg と Home は先頭、G と End は末尾、PageUp / PageDown は 1 画面、`/` `?` は名前を探す
// 入力行、n / N は次・前の当たり。g の 1 打目の印はどの鍵でも読んで消す。
// R の読み直し（#2226）と a A r F2 d Delete のファイル操作（#1014・ADR 0204 の決定 4）は
// run_explorer_command_key の 1 本へ。
void EditorController::accept(const ExplorerKey &intent)
{
    if (!state_.settings().explorer)
    {
        return;
    }
    const bool pending = take_explorer_g();
    switch (intent.key)
    {
    case ExplorerKeyKind::j:
    case ExplorerKeyKind::down:
        step_explorer(true);
        return;
    case ExplorerKeyKind::k:
    case ExplorerKeyKind::up:
        step_explorer(false);
        return;
    case ExplorerKeyKind::l:
    case ExplorerKeyKind::right:
        open_explorer_folder(state_.explorer().selected);
        return;
    case ExplorerKeyKind::enter:
        enter_explorer_row(state_.explorer().selected);
        return;
    case ExplorerKeyKind::h:
    case ExplorerKeyKind::left:
        collapse_explorer_row();
        return;
    case ExplorerKeyKind::esc:
        focus_explorer(false);
        return;
    case ExplorerKeyKind::g:
        press_explorer_g(pending);
        return;
    case ExplorerKeyKind::home:
    case ExplorerKeyKind::capital_g:
    case ExplorerKeyKind::end:
        jump_explorer_edge(intent.key != ExplorerKeyKind::home);
        return;
    case ExplorerKeyKind::page_up:
    case ExplorerKeyKind::page_down:
        page_explorer(intent.key == ExplorerKeyKind::page_down);
        return;
    case ExplorerKeyKind::slash:
    case ExplorerKeyKind::question:
        open_explorer_search(explorer_search_direction(intent.key));
        return;
    case ExplorerKeyKind::n:
    case ExplorerKeyKind::capital_n:
        repeat_explorer_search(intent.key == ExplorerKeyKind::capital_n);
        return;
    case ExplorerKeyKind::capital_r:
    case ExplorerKeyKind::a:
    case ExplorerKeyKind::capital_a:
    case ExplorerKeyKind::r:
    case ExplorerKeyKind::f2:
    case ExplorerKeyKind::d:
    case ExplorerKeyKind::delete_key:
        run_explorer_command_key(intent.key);
        return;
    }
}

// 面の行の上のマウス（決定 4 の改め #1388・ADR 0056 の決定 9）。押すと面に焦点を置いて行を覚え、
// 離した行が同じときだけ 1 回のクリック（click_explorer_row）にする。ダブルクリックの 2 打目は
// double_click_explorer が決める。
void EditorController::accept(const PointExplorer &intent)
{
    if (!state_.settings().explorer)
    {
        return;
    }
    const auto &tree = state_.explorer().tree;
    const auto rows = tree.visible_rows();
    switch (intent.pointing)
    {
    case ExplorerPointing::pressed:
        // 押した行は節の経路で覚える（押してから離すまでに子が届いて行がずれても取り違えない）。
        // 新しい押しは前のクリックの印を消す。2 打目と組むのは直前のクリックだけ。
        explorer_pressed_ = detail::explorer_path_at(tree, rows, intent.row);
        explorer_clicked_.reset();
        focus_explorer(true);
        return;
    case ExplorerPointing::released:
        release_explorer(detail::explorer_path_at(tree, rows, intent.row), intent.row);
        return;
    case ExplorerPointing::double_click:
        explorer_pressed_.reset();
        double_click_explorer(intent.row);
        return;
    }
}

// 離した行の節 released が押した節と同じときだけ 1 回のクリックにする。押した印は消し、クリックが
// 効いた節を覚える（ダブルクリックの 2 打目が同じ節かを見る）。
void EditorController::release_explorer(const std::optional<core::FilePath> &released,
                                        std::size_t row)
{
    const auto pressed = std::exchange(explorer_pressed_, std::nullopt);
    if (pressed.has_value() && released == pressed)
    {
        explorer_clicked_ = pressed;
        click_explorer_row(row, OpenedAs::transient);
    }
}

// ダブルクリックの 2 打目（決定 4 の改め #1388）。OS は「押す → 離す → DBLCLK → 離す」と送る。
// 1 打目は 1 回のクリックとして既に効いている（ファイルは開いた・フォルダは開閉した）。
// DBLCLK は 1 打目の押しから数 px の中でしか来ないので、2 打目は 1 打目と同じ節を指す。
// 1 打目が効いた節（explorer_clicked_）があれば、画面の行を引き直さずにその節として扱う
// （second_click_explorer）。1 打目の開閉や裏で届いた子で行が画面上でずれても、別の行を押さない
// （レビュー V-1391 の M-1）。行を引くのは効いた節が無いときだけ（押した行と離した行が違った・
// 間に別の操作が入った）で、1 回のクリックとして効かせ、ファイルなら焦点を本文へ移す（Enter と
// 同じ）。「…」の行は選ぶだけ・行の外は何もしない。2 打目の後の離しは押した印が無いので
// 何もしない。
void EditorController::double_click_explorer(std::size_t row)
{
    const auto clicked = std::exchange(explorer_clicked_, std::nullopt);
    if (clicked.has_value())
    {
        second_click_explorer(clicked.value());
        return;
    }
    const auto rows = state_.explorer().tree.visible_rows();
    if (row >= rows.size())
    {
        return;
    }
    const bool file = !rows[row].more && !rows[row].folder;
    click_explorer_row(row, OpenedAs::pinned);
    if (file)
    {
        focus_explorer(false);
    }
}

// 2 打目（DBLCLK）と、押した印の無い離し（DBLCLK の後の離し・何もしない）は、1 打目の知らせを
// 消さない（1 打目で開けなかった「開けませんでした」の 1 行がダブルクリックで消えない・レビュー
// V-1391b の R-b）。2 打目は 1 打目の節を開き直さないので、知らせが 2 回出ることも無い。押しは
// 新しいクリックの始まりなので、ほかの意図と同じに知らせを消す。
bool EditorController::keeps_explorer_notice(const EditorIntent &intent) const noexcept
{
    if (!std::holds_alternative<PointExplorer>(intent))
    {
        return false;
    }
    switch (std::get<PointExplorer>(intent).pointing)
    {
    case ExplorerPointing::pressed:
        return false;
    case ExplorerPointing::released:
        return !explorer_pressed_.has_value();
    case ExplorerPointing::double_click:
        return true;
    }
    std::unreachable();
}

// 1 打目が効いた節 path への 2 打目。節が見えていれば選ぶ。フォルダは何もしない（開いて閉じる、
// にしない）。ファイルは焦点を本文へ移し、開いたタブがあれば open_listed の 1 本でそのタブを
// アクティブにして固定する（開いていれば切り替えるだけで読まない・ADR 0179 の決定 4-3）。
// 読み中なら open_listed は要求の開き方を pinned に改めるだけ（揃えばアクティブになる）。どちらも
// 無いのは 1 打目で開けなかったとき（試し直さない・知らせは 1 打目の 1 行で、
// keeps_explorer_notice が 2 打目の後まで残す）。
void EditorController::second_click_explorer(const core::FilePath &path)
{
    const auto &tree = state_.explorer().tree;
    const auto node = tree.node_of(path);
    if (!node.has_value())
    {
        return;
    }
    const bool folder = tree.nodes()[node.value()].folder;
    const auto row = detail::explorer_row_of(tree, tree.visible_rows(), path);
    if (row.has_value())
    {
        select_explorer_row(row.value());
    }
    if (folder)
    {
        return;
    }
    focus_explorer(false);
    if (open_tab_of(path).has_value() || opening(path))
    {
        open_listed(path, std::nullopt, OpenedAs::pinned);
    }
}

// 面のホイール（決定 4）。先頭だけを送り、行数で切り詰める。選択は動かさない。
void EditorController::accept(const ScrollExplorer &intent)
{
    if (!state_.settings().explorer)
    {
        return;
    }
    ExplorerState explorer = state_.explorer();
    const std::size_t rows = explorer.tree.visible_rows().size();
    const auto last = static_cast<std::int64_t>(last_first(rows, explorer_page()));
    const auto moved = static_cast<std::int64_t>(explorer.first_visible) + intent.lines;
    explorer.first_visible = static_cast<std::size_t>(std::clamp<std::int64_t>(moved, 0, last));
    state_ = state_.with_explorer(std::move(explorer));
}

// マウスを載せた面の行（#1390・ADR 0056 の決定 3 の帯と同じ形）。画面の行のまま覚えるので、ホイール
// で行が送られると載った行も変わる。面が消えていれば何もしない（sync_explorer が消してある）。
// 見えている行の外（行の無い所）は explorer_view が値なしとして写すので、外から外へ動いただけなら
// 描き直さない（レビュー V-1428 の L-3）。画面の行のまま覚えるのは、窓が同じ値を送り直さないため。
void EditorController::accept(const HoverExplorer &intent)
{
    if (!state_.settings().explorer || state_.explorer().hovered == intent.line)
    {
        return;
    }
    ExplorerState explorer = state_.explorer();
    const std::size_t rows = explorer.tree.visible_rows().size();
    const std::size_t first = std::min(explorer.first_visible, rows);
    const std::size_t shown = std::min(first + explorer_page(), rows) - first;
    const auto on_row = [shown](std::optional<std::size_t> line)
    { return line.has_value() && line.value() < shown ? line : std::nullopt; };
    if (on_row(explorer.hovered) == on_row(intent.line))
    {
        repaint_ = false;
    }
    explorer.hovered = intent.line;
    state_ = state_.with_explorer(std::move(explorer));
}

std::optional<std::size_t> EditorController::explorer_hovered() const noexcept
{
    return state_.explorer().hovered;
}

// 操作「ルートのフォルダを選ぶ」の答え（決定 7）。`:set root=<path>` と同じく設定へ書く。
void EditorController::accept(const ExplorerRootChosen &intent)
{
    set_explorer_root(intent.folder);
}

// 面の幅のドラッグ（ADR 0162 の追補・施主決定 D78）。動かしている間は幅を状態に置くだけで設定に
// 書かない。離したら動かした幅を、ダブルクリックなら「無し」（既定の式）を persist_settings の 1 本
// で 1 回書く（同じ値なら書かない）。動かさずに離したときは書かない（押しただけで既定の式を
// 数字に変えない）。面が消えていれば何もしない（ドラッグの印だけ消す）。幅は入口で
// core::explorer_width_clamped の 1 本に収める（窓を経ない送り手でも、書いた値を自分の読みで
// 既定に戻さない・溢れない）。ドラッグの途中で面が閉じたら、設定の 1 本 sync_explorer がドラッグの
// 幅を捨てる。ドラッグ中の Esc（cancelled）はドラッグの幅を捨てて押す前の幅へ戻し、書かない
// （Issue #1413）。
void EditorController::accept(const ResizeExplorer &intent)
{
    if (!state_.settings().explorer)
    {
        explorer_dragged_.reset();
        return;
    }
    const auto width = core::explorer_width_clamped(intent.width_dips);
    auto settings = state_.settings();
    switch (intent.resizing)
    {
    case ExplorerResizing::dragged:
        explorer_dragged_ = width;
        return;
    case ExplorerResizing::released:
        if (!std::exchange(explorer_dragged_, std::nullopt).has_value())
        {
            return;
        }
        settings.explorer_width = width;
        break;
    case ExplorerResizing::reset:
        explorer_dragged_.reset();
        settings.explorer_width = std::nullopt;
        break;
    case ExplorerResizing::cancelled:
        explorer_dragged_.reset();
        return;
    }
    if (!persist_settings(std::move(settings)))
    {
        reject(ui_notice(core::UiMessage::settings_unsaved));
    }
}

std::optional<core::ExplorerWidth> EditorController::explorer_width() const noexcept
{
    // Zen の間は面を隠す（設定の値は変えない・ADR 0208 の決定 3）。
    if (!state_.settings().explorer || zen_ == core::ZenMode::on)
    {
        return std::nullopt;
    }
    return core::ExplorerWidth{explorer_dragged_.has_value() ? explorer_dragged_
                                                             : state_.settings().explorer_width};
}

// `:set root=.`（決定 7）。アクティブな文書のフォルダをルートにする。無題なら失敗の 1 行。
void EditorController::run_root_request(core::ExRootRequest request)
{
    switch (request)
    {
    case core::ExRootRequest::active_document_folder:
        break;
    }
    const auto &path = state_.document().path;
    const auto folder = path.has_value() ? core::folder_of(path.value()) : std::nullopt;
    if (!folder.has_value())
    {
        reject(core::DisplayText::parse("E32: No file name").value());
        return;
    }
    set_explorer_root(folder.value());
}

void EditorController::set_explorer_root(const core::FilePath &folder)
{
    auto settings = state_.settings();
    settings.root = folder;
    if (!persist_settings(std::move(settings)))
    {
        reject(ui_notice(core::UiMessage::settings_unsaved));
        return;
    }
    state_ = state_.with_command_message(
        detail::named_line(root_prefix, std::string(folder.text()), {}));
}

void EditorController::focus_explorer(bool focused)
{
    // Zen の間は隠れた木に焦点を置かない（ADR 0208 の決定 3）。
    if (state_.explorer().focused == focused || (focused && zen_ == core::ZenMode::on))
    {
        return;
    }
    ExplorerState explorer = state_.explorer();
    explorer.focused = focused;
    state_ = state_.with_explorer(std::move(explorer));
}

std::size_t EditorController::explorer_page() const noexcept
{
    // 面の先頭の行はルート名（採用案の表）。面の行数は窓の client の高さから窓が数えた面の行数
    // （VisibleLines.explorer_lines）から導き、本文の分割（ADR 0148）で変わらない（#1125・
    // ADR 0162 の追補）。寸法が届く前（0）だけ本文の見えている行数を面の行数とみなす。
    const std::size_t lines = explorer_lines_ > 0 ? explorer_lines_ : state_.scroll().visible_lines;
    return std::max<std::size_t>(lines, 2) - 1;
}

bool EditorController::explorer_focused() const noexcept
{
    return state_.settings().explorer && state_.explorer().focused && zen_ == core::ZenMode::off;
}

void EditorController::step_explorer(bool down)
{
    ExplorerState explorer = state_.explorer();
    const std::size_t rows = explorer.tree.visible_rows().size();
    if (rows == 0)
    {
        return;
    }
    explorer.selected = stepped(explorer.selected, rows, down);
    state_ = state_.with_explorer(followed(std::move(explorer), rows, explorer_page()));
}

void EditorController::select_explorer_row(std::size_t row)
{
    ExplorerState explorer = state_.explorer();
    const std::size_t rows = explorer.tree.visible_rows().size();
    explorer.selected = row;
    state_ = state_.with_explorer(followed(std::move(explorer), rows, explorer_page()));
}

// 1 回のクリック（決定 4 の改め #1388）。VS Code や Cursor と同じ手触り。選んで、フォルダなら
// 開閉する。ファイルなら一覧から開くのと同じ open_listed の道で opened_as の開き方で開く（焦点は
// 面に残す・失敗は 1 行・履歴は触らない・既に開いていればそのタブへ切り替える）。1 回のクリックは
// transient（プレビューのタブ・ADR 0179 の決定 3）。「…」の行は選ぶだけ。
void EditorController::click_explorer_row(std::size_t row, OpenedAs opened_as)
{
    select_explorer_row(row);
    ExplorerState explorer = state_.explorer();
    const auto rows = explorer.tree.visible_rows();
    if (rows[row].more)
    {
        return;
    }
    if (!rows[row].folder)
    {
        const auto path = explorer.tree.path_of(rows[row].node);
        if (path.has_value())
        {
            open_listed(path.value(), std::nullopt, opened_as);
        }
        return;
    }
    explorer.tree = explorer.tree.toggled(row);
    const std::size_t count = explorer.tree.visible_rows().size();
    state_ = state_.with_explorer(followed(std::move(explorer), count, explorer_page()));
    request_explorer_folder();
}

// 閉じたフォルダの行なら開いて、まだ読んでいなければ裏で読む（決定 5）。ほかの行は何もしない。
void EditorController::open_explorer_folder(std::optional<std::size_t> row)
{
    ExplorerState explorer = state_.explorer();
    const auto rows = explorer.tree.visible_rows();
    if (!row.has_value() || row.value() >= rows.size() || !rows[row.value()].folder ||
        rows[row.value()].open)
    {
        return;
    }
    explorer.tree = explorer.tree.toggled(row.value());
    const std::size_t count = explorer.tree.visible_rows().size();
    state_ = state_.with_explorer(followed(std::move(explorer), count, explorer_page()));
    request_explorer_folder();
}

// Enter（決定 4・6）。フォルダは開く。ファイルは一覧から開くのと同じ open_listed の道で開いて、
// 本文へ焦点を戻す（面は残す・失敗は 1 行・履歴は触らない）。
void EditorController::enter_explorer_row(std::optional<std::size_t> row)
{
    const ExplorerState &explorer = state_.explorer();
    const auto rows = explorer.tree.visible_rows();
    if (!row.has_value() || row.value() >= rows.size() || rows[row.value()].more)
    {
        return;
    }
    if (rows[row.value()].folder)
    {
        open_explorer_folder(row);
        return;
    }
    const auto path = explorer.tree.path_of(rows[row.value()].node);
    if (!path.has_value())
    {
        return;
    }
    focus_explorer(false);
    open_listed(path.value(), std::nullopt, OpenedAs::pinned);
}

void EditorController::collapse_explorer_row()
{
    ExplorerState explorer = state_.explorer();
    if (!explorer.selected.has_value())
    {
        return;
    }
    auto step = explorer.tree.collapsed_to_parent(explorer.selected.value());
    explorer.tree = std::move(step.tree);
    explorer.selected = step.row;
    const std::size_t count = explorer.tree.visible_rows().size();
    state_ = state_.with_explorer(followed(std::move(explorer), count, explorer_page()));
}

// 設定が変わった後と起動の 1 か所（決定 3）。ルートが変われば木を作り直して選択と券を捨て、
// 面を消したら焦点を本文へ戻し、出ていれば開いたまま読んでいないフォルダを頼む。
void EditorController::sync_explorer()
{
    const auto &settings = state_.settings();
    ExplorerState explorer = state_.explorer();
    bool changed = false;
    if (explorer.tree.root() != settings.root)
    {
        explorer =
            ExplorerState{settings.root.has_value() ? core::ExplorerTree(settings.root.value())
                                                    : core::ExplorerTree{},
                          std::nullopt, explorer.focused, 0};
        explorer_folder_.reset();
        explorer_stale_.clear();
        explorer_asked_.clear();
        explorer_failed_.clear();
        explorer_pressed_.reset();
        explorer_clicked_.reset();
        changed = true;
    }
    // ドラッグの途中で面が閉じたら（ToggleExplorer・`:set noexplorer` など、どの道でも設定の 1 本
    // persist_settings からここへ来る）、ドラッグは終わりで、ドラッグの幅は捨てて設定に書かない
    // （Issue #1380 の設計席の決め・ADR 0162 の追補 D78）。次に開いたときは覚えた幅。
    // 面が消えたら、ダブルクリックの 2 打目と組む印も捨てる（#1388・レビュー V-1391 の R-1）。
    if (!settings.explorer)
    {
        explorer_dragged_.reset();
        explorer_clicked_.reset();
        explorer_stale_.clear();
        explorer_asked_.clear();
    }
    // 面が消えたら載せた行も消す（次に出したとき、マウスが動くまで古い行を塗らない・#1390）。
    if (!settings.explorer && explorer.hovered.has_value())
    {
        explorer.hovered.reset();
        changed = true;
    }
    if (!settings.explorer && explorer.focused)
    {
        explorer.focused = false;
        changed = true;
    }
    if (changed)
    {
        state_ = state_.with_explorer(std::move(explorer));
    }
    refresh_explorer_on_show();
    request_explorer_folder();
}

// FolderPort は新しい要求で前の要求をやめる（ADR 0062 の決定 6）ので、エクスプローラーは port が
// 今の誰かの仕事を走らせていない間だけ頼む（1 つずつ）。今の仕事はエクスプローラーの控えか、
// 開いている Ctrl+P の面の券。それ以外（ルートを替えて捨てた控え・閉じた面の券）は上書きしてよい。
bool EditorController::folder_busy() const noexcept
{
    if (!folder_live_.has_value())
    {
        return false;
    }
    const std::uint64_t live = folder_live_.value();
    if (explorer_folder_.has_value() && explorer_folder_.value().ticket == live)
    {
        return true;
    }
    return live == palette_folder_.ticket && command_palette_active();
}

// 開いたまま読んでいないフォルダか読み直しの控えを 1 つ頼む（決定 5・#2226 の段 1）。面が消えて
// いる・port が仕事中・読むものが無いなら頼まない。打鍵・切り替え・上書き保存の道は呼ばない。
void EditorController::request_explorer_folder()
{
    if (!state_.settings().explorer || folder_busy())
    {
        return;
    }
    const auto folder = next_explorer_folder();
    if (!folder.has_value())
    {
        return;
    }
    const std::uint64_t ticket = ++folder_tickets_;
    ports_.folders.list(FolderRequest{folder.value(), ticket, FolderListingKind::entries});
    folder_live_ = ticket;
    const auto &tree = state_.explorer().tree;
    const auto node = tree.node_of(folder.value());
    const bool refresh = node.has_value() && tree.nodes()[node.value()].loaded;
    explorer_folder_ =
        ExplorerFolder{ticket, folder.value(), {}, refresh, take_explorer_asked(folder.value())};
}

std::optional<core::FilePath> EditorController::next_explorer_folder()
{
    requeue_stopped_explorer_folder();
    const auto &tree = state_.explorer().tree;
    const auto nodes = tree.nodes();
    const auto waiting = std::ranges::find_if(nodes, [](const core::ExplorerNode &node)
                                              { return node.folder && node.open && !node.loaded; });
    if (waiting != nodes.end())
    {
        return tree.path_of(static_cast<std::size_t>(waiting - nodes.begin()));
    }
    while (!explorer_stale_.empty())
    {
        core::FilePath folder = explorer_stale_.front();
        explorer_stale_.erase(explorer_stale_.begin());
        const auto node = tree.node_of(folder);
        if (node.has_value() && explorer_refreshable(node.value()))
        {
            return folder;
        }
    }
    return std::nullopt;
}

// FolderPort の collect の 1 本（ADR 0062 の決定 15・ADR 0162 の決定 5）。今の仕事の最後の batch で
// 仕事中の印を外し、エクスプローラーの控えの券の batch を木へ写す。面の分を含めて全部を返す。
std::vector<FolderBatch> EditorController::receive_folders()
{
    auto batches = ports_.folders.collect();
    for (FolderBatch &batch : batches)
    {
        if (folder_live_ == std::optional{batch.ticket} && batch.progress != FolderProgress::more)
        {
            folder_live_.reset();
        }
        if (explorer_folder_.has_value() && explorer_folder_.value().ticket == batch.ticket)
        {
            adopt_explorer_batch(explorer_folder_.value(), batch);
        }
    }
    return batches;
}

// pending は控え（explorer_folder_ の中身）。最後の batch で木へ置いて控えを消す。
void EditorController::adopt_explorer_batch(ExplorerFolder &pending, FolderBatch &batch)
{
    for (FolderEntry &entry : batch.entries)
    {
        pending.entries.push_back(
            core::ExplorerEntry{std::string(entry.path.file_name()), entry.folder, entry.hidden});
    }
    switch (batch.progress)
    {
    case FolderProgress::more:
        return;
    case FolderProgress::complete:
    case FolderProgress::truncated:
        std::erase(explorer_failed_, pending.folder);
        place_explorer_entries(pending.folder, pending.entries);
        break;
    case FolderProgress::failed:
        fail_explorer_folder(pending);
        break;
    }
    explorer_folder_.reset();
}

// 届いた子を木へ置く。節は経路で引き直し（前に置いた子で番号が変わる）、選んでいた節を選び続け、
// 面の先頭の行の節を先頭に保つ（読み直しで上に行が増えても見えている所が動かない・#2226 の段 1）。
// 選んでいた行が消えたら同じ番号の近くの行、先頭の行が消えたら同じ番号。
void EditorController::place_explorer_entries(const core::FilePath &folder,
                                              std::span<const core::ExplorerEntry> entries)
{
    ExplorerState explorer = state_.explorer();
    const auto node = explorer.tree.node_of(folder);
    if (!node.has_value())
    {
        return;
    }
    const auto before = explorer.tree.visible_rows();
    const auto kept = detail::explorer_path_at(explorer.tree, before, explorer.selected);
    const auto top = detail::explorer_path_at(explorer.tree, before, explorer.first_visible);
    explorer.tree = explorer.tree.loaded(node.value(), entries);
    const auto rows = explorer.tree.visible_rows();
    if (kept.has_value())
    {
        explorer.selected = detail::explorer_row_of(explorer.tree, rows, kept.value())
                                .value_or(explorer.selected.value_or(0));
    }
    if (top.has_value())
    {
        explorer.first_visible = detail::explorer_row_of(explorer.tree, rows, top.value())
                                     .value_or(explorer.first_visible);
    }
    state_ = state_.with_explorer(clamped(std::move(explorer), rows.size(), explorer_page()));
    // ファイル操作の後に覚えた行（#1014・ADR 0204 の決定 7）。
    select_wanted_explorer_row(folder);
}

// 未保存のタブのファイル（アクティブと脇の束・#1390）。面の行の未保存の印の出どころで、判定は
// save_state_of と脇の束の表示値（タブの「● 」と同じ値）。まだ読んでいない文書は未保存にならない。
std::vector<core::FilePath> EditorController::unsaved_files() const
{
    std::vector<core::FilePath> files;
    const auto &active = state_.document().path;
    if (active.has_value() &&
        save_state_of(state_.document(), state_.history().content_position()) !=
            core::SaveState::saved)
    {
        files.push_back(active.value());
    }
    for (const auto &tab : state_.parked())
    {
        const DocumentView &view = detail::parked_view(tab);
        if (view.path.has_value() && view.save_state != core::SaveState::saved)
        {
            files.push_back(view.path.value());
        }
    }
    return files;
}

// 面の 1 行の表示値。ファイルの行だけが印の色・アクティブ・未保存を持つ（同じファイルかは
// open_tab_of と同じ FilePort::same_file）。
ExplorerRowView EditorController::explorer_row_view(const core::ExplorerRow &row,
                                                    std::span<const core::FilePath> unsaved) const
{
    const auto &tree = state_.explorer().tree;
    ExplorerRowView view{row.more ? std::string{} : tree.nodes()[row.node].name,
                         row.depth,
                         row.folder,
                         row.open,
                         row.hidden,
                         row.more};
    if (row.more || row.folder)
    {
        return view;
    }
    view.mark = core::explorer_mark_role(view.name);
    const auto path = tree.path_of(row.node);
    if (!path.has_value())
    {
        return view;
    }
    const auto &active = state_.document().path;
    view.active = active.has_value() && ports_.files.same_file(active.value(), path.value());
    view.unsaved = std::ranges::any_of(unsaved, [&](const core::FilePath &file)
                                       { return ports_.files.same_file(file, path.value()); });
    return view;
}

// 面の表示値（決定 3・8）。面が消えていれば値なし（分岐 1 つ）。名前を写すのは first_visible から
// 面の行数（explorer_page）ぶんだけで、frame の費用は木の大きさではなく画面の行数に依る。
std::optional<ExplorerView> EditorController::explorer_view() const
{
    if (!state_.settings().explorer || zen_ == core::ZenMode::on)
    {
        return std::nullopt;
    }
    const ExplorerState &explorer = state_.explorer();
    const auto rows = explorer.tree.visible_rows();
    const std::size_t first = std::min(explorer.first_visible, rows.size());
    const std::size_t last = std::min(first + explorer_page(), rows.size());
    const auto unsaved = unsaved_files();
    std::vector<ExplorerRowView> views;
    views.reserve(last - first);
    for (std::size_t index = first; index < last; ++index)
    {
        views.push_back(explorer_row_view(rows[index], unsaved));
    }
    // 載せた画面の行が見えている行の外（行の無い所）なら値なし。
    std::optional<std::size_t> hovered;
    if (explorer.hovered.has_value() && explorer.hovered.value() < views.size())
    {
        hovered = first + explorer.hovered.value();
    }
    return ExplorerView{explorer.tree.root(),
                        std::move(views),
                        rows.size(),
                        explorer.selected,
                        explorer.focused,
                        first,
                        explorer_width().value_or(core::ExplorerWidth{}),
                        hovered};
}

// ---------------------------------------------------------------- 読み直し（#2226 の段 1）

// 窓が前面に戻った合図（決め 2 の (b)・5）。状態は頼むまでは変えないので描き直さない。起動の最初の
// 前面では読み込み済みのフォルダが無いので何も頼まない。開いているタブのファイルの外の変更も同じ
// 合図で裏に確かめる（ADR 0202 の決定 3・段 2・EditorControllerOutsideChecks.cpp）。
// 起動の表示の間（最初の frame の合図 FirstFramePresented より前・ShowWindow が送る前面化）に来た
// 前面化は、開いた文書を読んだばかりなので外の変更を確かめない（ADR 0202 の追補
// 4）。前面に出られずに 起動したときは、後で初めて Nib へ戻った前面化から確かめる。
// エクスプローラーは読み込み済みのフォルダだけを読み直すので、起動の最初の前面化では読み込み済みが
// 無く何も頼まない（ADR 0162 の決め 2 の (b)）。起動の後にフォルダを読み込んでから最初に前面へ来た
// ときの読み直しは今のまま残す。
void EditorController::accept(const WindowActivated &)
{
    repaint_ = false;
    refresh_explorer(false);
    if (first_frame_presented_)
    {
        request_outside_check();
    }
}

// 操作「エクスプローラーを読み直す」（決め 2 の (c)・面の R と同じ）。
void EditorController::accept(const RefreshExplorer &)
{
    refresh_explorer(true);
}

// 開いていて読み込み済みで見えているフォルダを、届いていないものに重ねずに控えへ足し、足せたら
// 1 つ頼む（決め 1・3）。読み込み済みの印は残すので、届くまで木は前の中身のまま。面が消えていれば
// 何もしない。閉じた枝とまだ読んでいない枝は読まない。前の読みが失敗したフォルダは手の読み直し
// だけが頼む（裁定 m1）。
void EditorController::refresh_explorer(bool by_hand)
{
    if (!state_.settings().explorer)
    {
        return;
    }
    bool marked = false;
    for (std::size_t node = 0; node < state_.explorer().tree.nodes().size(); ++node)
    {
        marked = mark_explorer_node(node, by_hand) || marked;
    }
    if (marked)
    {
        request_explorer_folder();
    }
}

bool EditorController::mark_explorer_node(std::size_t node, bool by_hand)
{
    const auto folder =
        explorer_refreshable(node) ? state_.explorer().tree.path_of(node) : std::nullopt;
    return folder.has_value() && (by_hand || !explorer_failed(folder.value())) &&
           mark_explorer_stale(folder.value(), false, by_hand);
}

// 面を消している間に新しいファイルを保存していたら、面が出たときに 1 回だけ読み直す（裁定 m2）。
// 起動で面が最初に出るときは印が無いので、初めての読みだけで二重に読まない。
void EditorController::refresh_explorer_on_show()
{
    if (state_.settings().explorer && explorer_stale_on_show_)
    {
        explorer_stale_on_show_ = false;
        refresh_explorer(false);
    }
}

void EditorController::fail_explorer_folder(const ExplorerFolder &pending)
{
    if (!explorer_failed(pending.folder))
    {
        explorer_failed_.push_back(pending.folder);
    }
    // 初めての読みは行を残し、子の無い読み終えたフォルダにする（合図では頼み直さない）。
    if (!pending.refresh)
    {
        place_explorer_entries(pending.folder, {});
    }
    if (!pending.refresh || pending.by_hand)
    {
        state_ = state_.with_command_message(
            // 読めないフォルダの知らせ（ADR 0162 の決定 5）。名前は置き場 {0}。
            detail::named_line(core::UiMessage::explorer_folder_unreadable,
                               state_.display_language(), shown_name(pending.folder), {}));
    }
}

bool EditorController::explorer_failed(const core::FilePath &folder) const
{
    return std::ranges::find(explorer_failed_, folder) != explorer_failed_.end();
}

bool EditorController::take_explorer_asked(const core::FilePath &folder)
{
    return std::erase(explorer_asked_, folder) > 0;
}

// Ctrl+P の面が port を取って読みを止めたときの戻しの 1 本（面を開く request_folder が呼ぶ・
// #2282。次の探しの入口でも、止まった控えが残っていれば同じく戻す）。読み込み済みのフォルダ
// （読み直し）なら控えの先頭へ戻す（まだ読んでいないフォルダは次の探しが拾う）。手で頼んだ印も戻す。
void EditorController::requeue_stopped_explorer_folder()
{
    if (!explorer_folder_.has_value())
    {
        return;
    }
    const ExplorerFolder stopped = std::move(explorer_folder_.value());
    explorer_folder_.reset();
    if (!stopped.refresh)
    {
        return;
    }
    if (stopped.by_hand)
    {
        explorer_asked_.push_back(stopped.folder);
    }
    if (std::ranges::find(explorer_stale_, stopped.folder) == explorer_stale_.end())
    {
        explorer_stale_.insert(explorer_stale_.begin(), stopped.folder);
    }
}

// 保存でファイルが新しく出来るか名前が変わるか（決め 2 の (a)）は、文書のパスと違う所へ書く（無題・
// 名前を付けて・`:w
// 名前`・`:saveas`）か、消されたファイルを書き直すときか、名前だけの文書（#2251）を
// 初めて書くとき。面が出ていて、親フォルダが見えていて読み込み済みのときだけ比べる（面が消えて
// いる・読むフォルダが無い保存は FilePort を呼ばない）。
std::optional<core::FilePath>
EditorController::explorer_folder_saved_into(const Document &document,
                                             const SaveDocument &intent) const
{
    if (!state_.settings().explorer)
    {
        return std::nullopt;
    }
    const auto parent = core::folder_of(intent.path);
    const auto folder =
        parent.has_value() ? refreshable_explorer_folder(parent.value()) : std::nullopt;
    return folder.has_value() && saves_new_file(document, intent) ? folder : std::nullopt;
}

// 面が消えていてルートがあり、保存で新しいファイルが出来るか（裁定 m2）。
bool EditorController::explorer_stale_on_show(const Document &document,
                                              const SaveDocument &intent) const
{
    return !state_.settings().explorer && state_.settings().root.has_value() &&
           saves_new_file(document, intent);
}

bool EditorController::saves_new_file(const Document &document, const SaveDocument &intent) const
{
    return !document.path.has_value() || absent_from_disk(document.disk) ||
           !ports_.files.same_file(document.path.value(), intent.path);
}

void EditorController::follow_new_file(const std::optional<core::FilePath> &folder, bool stale)
{
    if (folder.has_value())
    {
        refresh_explorer_folder(folder.value());
    }
    explorer_stale_on_show_ = explorer_stale_on_show_ || stale;
}

// folder と同じフォルダ（core::same_folder の畳み方）の、見えていて読み込み済みの節の経路。
std::optional<core::FilePath>
EditorController::refreshable_explorer_folder(const core::FilePath &folder) const
{
    const auto &tree = state_.explorer().tree;
    for (std::size_t node = 0; node < tree.nodes().size(); ++node)
    {
        const auto path = explorer_refreshable(node) ? tree.path_of(node) : std::nullopt;
        if (path.has_value() && core::same_folder(path.value(), folder))
        {
            return path;
        }
    }
    return std::nullopt;
}

// 書けた後の 1 つ（決め 2 の (a)）。今読んでいるフォルダでも控える（書く前に走った読みには新しい
// ファイルが無いかもしれない）。
void EditorController::refresh_explorer_folder(const core::FilePath &folder)
{
    if (mark_explorer_stale(folder, true, false))
    {
        request_explorer_folder();
    }
}

bool EditorController::mark_explorer_stale(const core::FilePath &folder, bool in_flight,
                                           bool by_hand)
{
    const bool listing = explorer_folder_.has_value() && explorer_folder_.value().folder == folder;
    // 手で頼んだら、今読んでいる分の失敗も知らせる（重ねて頼まないとき）か、控えに印を付ける。
    if (by_hand && listing && !in_flight)
    {
        explorer_folder_.value().by_hand = true;
    }
    else if (by_hand && std::ranges::find(explorer_asked_, folder) == explorer_asked_.end())
    {
        explorer_asked_.push_back(folder);
    }
    if ((listing && !in_flight) ||
        std::ranges::find(explorer_stale_, folder) != explorer_stale_.end())
    {
        return false;
    }
    explorer_stale_.push_back(folder);
    return true;
}

bool EditorController::explorer_refreshable(std::size_t node) const
{
    const auto nodes = state_.explorer().tree.nodes();
    if (node >= nodes.size() || !nodes[node].folder || !nodes[node].open || !nodes[node].loaded)
    {
        return false;
    }
    for (auto parent = nodes[node].parent; parent.has_value();
         parent = nodes[parent.value()].parent)
    {
        if (!nodes[parent.value()].open)
        {
            return false;
        }
    }
    return true;
}
} // namespace nenenib::application
