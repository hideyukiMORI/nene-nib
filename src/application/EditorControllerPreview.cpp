#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "CaretMotion.hpp"
#include "ClipboardOperation.hpp"
#include "DisplayText.hpp"
#include "EditBoundary.hpp"
#include "EditorIntent.hpp"
#include "ExPreviewRequest.hpp"
#include "FilePath.hpp"
#include "ImageOutcome.hpp"
#include "ImageRequest.hpp"
#include "LineEnding.hpp"
#include "LineNumber.hpp"
#include "MarkdownFailure.hpp"
#include "MarkdownOutcome.hpp"
#include "MarkdownParse.hpp"
#include "MarkdownRequest.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PreviewAnchoredBlock.hpp"
#include "PreviewBlock.hpp"
#include "PreviewFullRoute.hpp"
#include "PreviewImageWindow.hpp"
#include "PreviewImages.hpp"
#include "PreviewPlacement.hpp"
#include "PreviewPoint.hpp"
#include "PreviewScrollSettled.hpp"
#include "PreviewSelection.hpp"
#include "PreviewSelectionText.hpp"
#include "PreviewTableGesture.hpp"
#include "PreviewTableGrip.hpp"
#include "PreviewTableScroll.hpp"
#include "PreviewTableScrolls.hpp"
#include "PreviewView.hpp"
#include "QuantityText.hpp"
#include "ScrollState.hpp"
#include "SelectionAnchoring.hpp"
#include "SetPreviewPlacement.hpp"
#include "TogglePreviewTask.hpp"
#include "UiMessage.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimMode.hpp"
#include "VimSpecialKey.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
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

// 解析の結果の画像の状態（ADR 0155 の追補 50）。画像の節が無ければ null。同じ文書の前の状態
// previous から同じ経路の状態を引き継ぐ（読めた画素を頼み直さない）。
[[nodiscard]] std::shared_ptr<const PreviewImages>
images_of(const core::MarkdownDocument &document, const std::optional<core::FilePath> &base,
          const PreviewImages *previous)
{
    if (document.images.empty())
    {
        return nullptr;
    }
    return std::make_shared<const PreviewImages>(PreviewImages::of(document, base, previous));
}

// 見せている結果の block の印の位置（タスクでない・範囲の外なら nullopt）。
[[nodiscard]] std::optional<std::size_t> task_mark_of(const PreviewView &preview, std::size_t block)
{
    if (preview.document == nullptr || block >= preview.document->blocks.size())
    {
        return std::nullopt;
    }
    const auto &task = preview.document->blocks.at(block).task;
    if (!task.has_value())
    {
        return std::nullopt;
    }
    return task.value().mark_offset;
}

// 印の前後を含む 3 バイトが `[ ]` `[x]` `[X]` か。
[[nodiscard]] bool task_mark_shape(std::string_view around) noexcept
{
    return around.size() == 3U && around.front() == '[' && around.back() == ']' &&
           (around.at(1) == ' ' || around.at(1) == 'x' || around.at(1) == 'X');
}

// 全面プレビューの間も写す意図のうち、タブ・窓・枠・面の側（passes_full_preview の続き・
// CPP-012 の関数の長さで分ける）。起動の問いの答え（RestoreAutosave は新しいタブを足して切り替える
// だけ・DiscardAutosave は残骸を forget するだけ）と ToggleBookmark（bookmarks のファイルだけを
// 書く）は本文を書かないので通す（ADR 0155 の 2026-11-25 の追補・#2031）。ToggleRootBookmark
// （folders.v1 だけを書く・ADR 0198 の決定 3）と ToggleRestoreWindow（window.v1 だけを書く・ADR
// 0199）も 同じ。エクスプローラーの読み直し（RefreshExplorer・#2226）とファイル操作
// （RunExplorerAction・#1014）は面の意図と同じく通す。スニペットのフォルダを開く・読み直す
// （OpenSnippetFolder・ReloadSnippets・ADR 0205）も本文を書かないので通す。Zen の出入り
// （ToggleZen・ADR 0208）も通す（プレビューは同じ 80 桁の枠で見せる）。帯のタブのドラッグ
// （DragTab・ADR 0056 の 2026-12-22 の追補）も切り替えと同じく通す。カスタマイズを開く
// （OpenCustomization・#2443）もファイルを開くのと同じく通す。
[[nodiscard]] bool passes_full_preview_window(const EditorIntent &intent) noexcept
{
    return std::holds_alternative<NewTab>(intent) || std::holds_alternative<SwitchTab>(intent) ||
           std::holds_alternative<DragTab>(intent) || std::holds_alternative<PinTab>(intent) ||
           std::holds_alternative<WalkRecentTab>(intent) ||
           std::holds_alternative<SettleRecentTab>(intent) ||
           std::holds_alternative<CloseTab>(intent) || std::holds_alternative<ScrollTabs>(intent) ||
           std::holds_alternative<OpenTabList>(intent) ||
           std::holds_alternative<EndSession>(intent) ||
           std::holds_alternative<RestoreAutosave>(intent) ||
           std::holds_alternative<DiscardAutosave>(intent) ||
           std::holds_alternative<ToggleBookmark>(intent) ||
           std::holds_alternative<ToggleRootBookmark>(intent) ||
           std::holds_alternative<ToggleRestoreWindow>(intent) ||
           std::holds_alternative<ToggleZen>(intent) ||
           std::holds_alternative<OpenOperationList>(intent) ||
           std::holds_alternative<SelectDisplay>(intent) ||
           std::holds_alternative<SelectLanguage>(intent) ||
           std::holds_alternative<SelectSyntax>(intent) ||
           std::holds_alternative<ScrollPaletteList>(intent) ||
           std::holds_alternative<SplitPane>(intent) ||
           std::holds_alternative<SwitchPane>(intent) ||
           std::holds_alternative<ClosePane>(intent) ||
           std::holds_alternative<TogglePreview>(intent) ||
           std::holds_alternative<TogglePreviewTask>(intent) ||
           std::holds_alternative<SetPreviewPlacement>(intent) ||
           std::holds_alternative<ToggleExplorer>(intent) ||
           std::holds_alternative<ExplorerKey>(intent) ||
           std::holds_alternative<PointExplorer>(intent) ||
           std::holds_alternative<ScrollExplorer>(intent) ||
           std::holds_alternative<ExplorerRootChosen>(intent) ||
           std::holds_alternative<ResizeExplorer>(intent) ||
           std::holds_alternative<RefreshExplorer>(intent) ||
           std::holds_alternative<RunExplorerAction>(intent) ||
           std::holds_alternative<OpenSnippetFolder>(intent) ||
           std::holds_alternative<ReloadSnippets>(intent) ||
           std::holds_alternative<OpenCustomization>(intent);
}

// 全面プレビューの間も今までどおり写す意図（ADR 0155 の改訂 17）。タブ（帯・Ctrl+Tab・`gt` は鍵の
// 側）・Ctrl+P と入力行・F1・窓と枠と面の操作・保存と開く・表示の選択・合図と裏の仕事・
// チェックボックスのクリック（追補 24 の唯一の例外）。使う人の操作でない意図（合図・裏の仕事・窓の
// 寸法）は not_user_operation の 1 本を経て全部通す。ここに無い意図は key_route が鍵ごとに決め、
// どれにも当たらなければ本文に届かない（refuse）。新しい意図を足すときは、ここか key_route に書く。
// 設定の面の意図 8 つも通す（F1 の一覧から全面の間に開ける・#1835 のレビュー M1）。リンクの札の
// 意図 2 つも通す（札の Esc は全面を抜けずに札を閉じる・#1869 の段 L2）。表の横の送り
// （ScrollPreviewTable・#1883）も通す（縦の錨は動かさない）。
[[nodiscard]] bool passes_full_preview(const EditorIntent &intent) noexcept
{
    return detail::not_user_operation(intent) || std::holds_alternative<SelectEditMode>(intent) ||
           std::holds_alternative<OpenDocument>(intent) ||
           std::holds_alternative<SaveDocument>(intent) ||
           std::holds_alternative<CancelComposition>(intent) ||
           std::holds_alternative<DropText>(intent) ||
           std::holds_alternative<CancelTextDrag>(intent) ||
           std::holds_alternative<AdjustFontSize>(intent) ||
           std::holds_alternative<CommandText>(intent) ||
           std::holds_alternative<EditCommand>(intent) ||
           std::holds_alternative<SubmitCommand>(intent) ||
           std::holds_alternative<CancelCommand>(intent) ||
           std::holds_alternative<PasteCommand>(intent) ||
           std::holds_alternative<OpenCommandPalette>(intent) ||
           std::holds_alternative<OpenProjectSearch>(intent) ||
           std::holds_alternative<ActivateCommandChoice>(intent) ||
           std::holds_alternative<SearchHop>(intent) ||
           std::holds_alternative<OpenContextMenu>(intent) ||
           std::holds_alternative<OpenTabMenu>(intent) ||
           std::holds_alternative<OpenExplorerMenu>(intent) ||
           std::holds_alternative<CopyTabName>(intent) ||
           std::holds_alternative<RevealTab>(intent) ||
           std::holds_alternative<PointContextMenu>(intent) ||
           std::holds_alternative<StepContextMenu>(intent) ||
           std::holds_alternative<ChooseContextMenu>(intent) ||
           std::holds_alternative<CloseContextMenu>(intent) || detail::is_settings_intent(intent) ||
           detail::is_vim_keys_intent(intent) || std::holds_alternative<ClickPreviewLink>(intent) ||
           std::holds_alternative<ActOnLinkCard>(intent) ||
           std::holds_alternative<ScrollPreviewTable>(intent) || passes_full_preview_window(intent);
}

// 通常モードの矢印・PgUp / PgDn・Ctrl+Home / End（改訂 17）。左右と行頭・行末・語は届くが何も
// しない。Shift つきは選択（N5b）。表は CaretMotion の全値を 1 回ずつ持つ。
using PreviewMotionRow = std::pair<core::CaretMotion, PreviewFullRoute>;
constexpr std::array<PreviewMotionRow, 12> preview_motions{{
    {core::CaretMotion::previous_character, PreviewFullRoute::ignore},
    {core::CaretMotion::next_character, PreviewFullRoute::ignore},
    {core::CaretMotion::previous_word, PreviewFullRoute::ignore},
    {core::CaretMotion::next_word, PreviewFullRoute::ignore},
    {core::CaretMotion::previous_line, PreviewFullRoute::line_up},
    {core::CaretMotion::next_line, PreviewFullRoute::line_down},
    {core::CaretMotion::line_start, PreviewFullRoute::ignore},
    {core::CaretMotion::line_end, PreviewFullRoute::ignore},
    {core::CaretMotion::page_up, PreviewFullRoute::page_up},
    {core::CaretMotion::page_down, PreviewFullRoute::page_down},
    {core::CaretMotion::document_start, PreviewFullRoute::top},
    {core::CaretMotion::document_end, PreviewFullRoute::bottom},
}};

// Vim の NORMAL の文字の鍵（改訂 17）。`:` は Ex の入力行を開く（engine へ）。
using PreviewCharacterRow = std::pair<char32_t, PreviewFullRoute>;
constexpr std::array<PreviewCharacterRow, 6> preview_vim_characters{{
    {U'j', PreviewFullRoute::line_down},
    {U'k', PreviewFullRoute::line_up},
    {U'G', PreviewFullRoute::bottom},
    {U'g', PreviewFullRoute::vim_g},
    {U':', PreviewFullRoute::pass},
    {U'y', PreviewFullRoute::copy},
}};

// Vim の特別な鍵（改訂 17）。Esc はどのモードでも戻る。表に無い鍵は本文に届かない。
using PreviewSpecialRow = std::pair<core::VimSpecialKey, PreviewFullRoute>;
constexpr std::array<PreviewSpecialRow, 14> preview_vim_specials{{
    {core::VimSpecialKey::escape, PreviewFullRoute::leave},
    {core::VimSpecialKey::arrow_down, PreviewFullRoute::line_down},
    {core::VimSpecialKey::arrow_up, PreviewFullRoute::line_up},
    {core::VimSpecialKey::arrow_left, PreviewFullRoute::ignore},
    {core::VimSpecialKey::arrow_right, PreviewFullRoute::ignore},
    {core::VimSpecialKey::home, PreviewFullRoute::ignore},
    {core::VimSpecialKey::end, PreviewFullRoute::ignore},
    {core::VimSpecialKey::page_down, PreviewFullRoute::page_down},
    {core::VimSpecialKey::page_up, PreviewFullRoute::page_up},
    {core::VimSpecialKey::control_d, PreviewFullRoute::half_down},
    {core::VimSpecialKey::control_u, PreviewFullRoute::half_up},
    {core::VimSpecialKey::control_f, PreviewFullRoute::page_down},
    {core::VimSpecialKey::control_b, PreviewFullRoute::page_up},
    {core::VimSpecialKey::control_a, PreviewFullRoute::select_all},
}};

template <typename Row, typename Key>
[[nodiscard]] PreviewFullRoute route_in(std::span<const Row> rows, Key key,
                                        PreviewFullRoute missing) noexcept
{
    const auto found = std::ranges::find(rows, key, &Row::first);
    return found == rows.end() ? missing : found->second;
}

// Vim の鍵の行き先。文字の鍵は NORMAL のときだけ表を引き、INSERT と VISUAL の文字は本文に
// 届かない。確定した検索（VimSearchPattern）も届かない。
[[nodiscard]] PreviewFullRoute vim_key_route(const core::VimKey &key, core::VimMode mode) noexcept
{
    if (const auto *special = std::get_if<core::VimSpecialKey>(&key); special != nullptr)
    {
        return route_in(std::span<const PreviewSpecialRow>(preview_vim_specials), *special,
                        PreviewFullRoute::refuse);
    }
    const auto *character = std::get_if<core::VimCharacter>(&key);
    if (character == nullptr || mode != core::VimMode::normal)
    {
        return PreviewFullRoute::refuse;
    }
    return route_in(std::span<const PreviewCharacterRow>(preview_vim_characters), character->code,
                    PreviewFullRoute::refuse);
}

// 通常モードの矢印の行き先。Shift つきは選択（N5b）。
[[nodiscard]] PreviewFullRoute motion_route(const MoveCaret &move) noexcept
{
    return move.anchoring == core::SelectionAnchoring::extend
               ? PreviewFullRoute::select
               : route_in(std::span<const PreviewMotionRow>(preview_motions), move.motion,
                          PreviewFullRoute::ignore);
}

// Esc とホイールとマウスの行き先。Esc は通常モードでは CancelSelection。ホイールは本文の上でも
// もう 1 つの枠の上でも錨を送る。Ctrl+A と全面のマウス（PointPreview）は選択（改訂 18）。本文の
// マウスの意図（PlaceCaret・PointText）は全面の間は ui が送らず、届いても何もしない。
[[nodiscard]] PreviewFullRoute pointer_route(const EditorIntent &intent) noexcept
{
    if (std::holds_alternative<CancelSelection>(intent))
    {
        return PreviewFullRoute::leave;
    }
    if (std::holds_alternative<ScrollLines>(intent) || std::holds_alternative<ScrollPane>(intent))
    {
        return PreviewFullRoute::wheel;
    }
    if (std::holds_alternative<SelectAll>(intent))
    {
        return PreviewFullRoute::select_all;
    }
    if (std::holds_alternative<PointPreview>(intent))
    {
        return PreviewFullRoute::select;
    }
    // ミニマップの押し（PointMinimap）も、全面の間は面が無いので ui が送らず、届いても何もしない。
    // 選んだ文字の掴みと動かし（#2186）も本文のマウスで、全面の間は ui が送らない。離す・やめるは
    // 掴みを終わらせるために通す（passes_full_preview・全面の間は本文に触れない・レビュー n1）。
    const bool body_pointer =
        std::holds_alternative<PlaceCaret>(intent) || std::holds_alternative<PointText>(intent) ||
        std::holds_alternative<PointMinimap>(intent) || std::holds_alternative<HoldText>(intent) ||
        std::holds_alternative<DragText>(intent);
    return body_pointer ? PreviewFullRoute::ignore : PreviewFullRoute::refuse;
}

// 通常モードのクリップボードと文字の行き先（ほかは pointer_route）。コピーは選択の口（N5b）、
// 通常モードの Space は追補 25 の切り替え。
[[nodiscard]] PreviewFullRoute other_route(const EditorIntent &intent, core::EditMode mode) noexcept
{
    if (const auto *clipboard = std::get_if<ClipboardAction>(&intent); clipboard != nullptr)
    {
        return clipboard->operation == ClipboardOperation::copy ? PreviewFullRoute::copy
                                                                : PreviewFullRoute::refuse;
    }
    if (const auto *text = std::get_if<InsertText>(&intent); text != nullptr)
    {
        return mode == core::EditMode::ordinary && text->utf8 == " " ? PreviewFullRoute::task
                                                                     : PreviewFullRoute::refuse;
    }
    return pointer_route(intent);
}

// passes_full_preview に当たらなかった意図の行き先。Esc は Vim では VimKeyPress の Esc。
[[nodiscard]] PreviewFullRoute key_route(const EditorIntent &intent, core::EditMode mode,
                                         core::VimMode vim_mode) noexcept
{
    if (const auto *press = std::get_if<VimKeyPress>(&intent); press != nullptr)
    {
        return vim_key_route(press->key, vim_mode);
    }
    if (const auto *move = std::get_if<MoveCaret>(&intent); move != nullptr)
    {
        return motion_route(*move);
    }
    return other_route(intent, mode);
}

[[nodiscard]] PreviewFullRoute preview_full_route(const EditorIntent &intent, core::EditMode mode,
                                                  core::VimMode vim_mode) noexcept
{
    return passes_full_preview(intent) ? PreviewFullRoute::pass : key_route(intent, mode, vim_mode);
}

// ホイールの行数（route が wheel のときだけ呼ぶ）。
[[nodiscard]] std::int64_t wheel_lines(const EditorIntent &intent) noexcept
{
    if (const auto *pane = std::get_if<ScrollPane>(&intent); pane != nullptr)
    {
        return pane->lines;
    }
    const auto *lines = std::get_if<ScrollLines>(&intent);
    return lines == nullptr ? 0 : lines->lines;
}
} // namespace

// ---------------------------------------------------------------- プレビュー（ADR 0155）

// Ctrl+Shift+M は off → side → full → off と巡る（施主決定 D77・ADR 0155 の追補 #1354）。次の
// 見せ方は純関数 cycled_preview_placement の 1 本が決め、遷移は place_preview の 1 本が行う。
void EditorController::accept(const TogglePreview &)
{
    place_preview(cycled_preview_placement(state_.preview_placement()));
}

// 側の枠を開く（決定 3）。開く前に、前に開いていたときの残りを捨てる（たまりが空でないと次の合図が
// 来ない・ADR 0062 の決定 15 と同じ）。
void EditorController::open_side_preview()
{
    static_cast<void>(ports_.markdown.collect());
    static_cast<void>(take_preview_images());
    settle_follow();
    state_ = state_.with_preview(PreviewView{});
    request_preview(true);
}

// チェックボックスの切り替え（ADR 0155 の追補 24）。見せている結果の印の位置を今の本文で確かめ、
// `[ ]` なら `x`、`[x]` `[X]` なら ` ` に置き換える Edit 1 つ（undo 1 単位・restore はそのときの
// キャレット）。プレビューの枠を押しても本文のキャレットは動かないので（ADR 0155）、選択と追従の
// 頼みは編集の前のまま残す（1 バイトを 1 バイトに置き換えるので位置はずれない）。描き直しは改訂
// 番号が進んだ本文を PreviewTick が頼む道（決定 8）で、新しい要求の道は足さない。
void EditorController::accept(const TogglePreviewTask &intent)
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    const auto mark = task_mark_of(*preview, intent.block);
    const std::size_t size = state_.text().size_bytes();
    if (!mark.has_value() || mark.value() == 0U || mark.value() + 2U > size ||
        !task_mark_shape(state_.text().text_range(core::Offset{mark.value() - 1U},
                                                  core::Offset{mark.value() + 2U})))
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_preview_task_stale));
        return;
    }
    const core::Offset at{mark.value()};
    const bool checked = state_.text().text_range(at, core::Offset{at.value + 1U}) != " ";
    const auto selection = state_.selection();
    // 保留の追従は打った本文の印（#1363）ごと戻す。1 文字を同じ桁で置き換えるので位置は変わらない。
    const auto follow = pending_follow_;
    const bool typed = pending_typed_;
    replace(core::OffsetRange{at, core::Offset{at.value + 1U}}, checked ? " " : "x",
            core::EditBoundary::separate);
    state_ = state_.with_selection(selection);
    pending_follow_ = follow;
    pending_typed_ = typed;
}

// 打つのを止めてから 1 tick 以上たった本文だけを頼む（決定 8）。比べるのは履歴の位置ではなく改訂番
// 号。頼まなかった合図は見えるものを変えない（見た改訂番号は描かない）ので描き直さない（ADR 0155 の
// 追補・#813）。結果を採るのは WorkCompleted の道。見える範囲の画像もここで頼む（本文の送りで錨が動
// いた分・追補 50）。画像を頼んでも見えるものは変わらないので描き直さない。
void EditorController::accept(const PreviewTick &)
{
    repaint_ = false;
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    const std::size_t revision = state_.history().revision();
    if (revision == preview->seen_revision && revision != preview->requested_revision)
    {
        repaint_ = true;
        request_preview(false);
        request_preview_images();
        return;
    }
    if (revision != preview->seen_revision)
    {
        PreviewView view = *preview;
        view.seen_revision = revision;
        state_ = state_.with_shown_preview(std::move(view));
    }
    request_preview_images();
}

void EditorController::request_preview(bool fresh)
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    PreviewView view = *preview;
    const std::size_t revision = state_.history().revision();
    view.requested_revision = revision;
    view.seen_revision = revision;
    if (fresh)
    {
        view.document.reset();
        view.anchor_block.reset();
        view.images.reset();
        view.notice.reset();
        view.follows = true;
        view.nudge = 0.0F;
        view.pending = 0;
    }
    // 券は頼まなくても進め、前の要求の結果を捨てる（決定 6）。
    view.ticket = ++preview_tickets_;
    if (state_.text().size_bytes() > core::preview_byte_limit)
    {
        view.notice = ui_notice(core::UiMessage::notice_preview_too_large,
                                {core::binary_size_text(core::preview_byte_limit)});
        state_ = state_.with_shown_preview(std::move(view));
        return;
    }
    auto text = std::make_shared<const std::string>(state_.text().text());
    ports_.markdown.parse(MarkdownRequest{view.ticket, std::move(text), state_.display_language()});
    state_ = state_.with_shown_preview(std::move(view));
}

void EditorController::collect_preview()
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    PreviewView view = *preview;
    bool changed = false;
    for (MarkdownOutcome &outcome : ports_.markdown.collect())
    {
        if (outcome.ticket != view.ticket)
        {
            continue;
        }
        if (outcome.result)
        {
            view.document =
                std::make_shared<const core::MarkdownDocument>(std::move(outcome.result).value());
            // 錨の要素の番号は前の結果の要素を指すので、差し替えたら捨てて錨から引く（#1894）。
            view.anchor_block.reset();
            view.images = images_of(*view.document, state_.document().path, view.images.get());
            view.notice.reset();
            // 選択の位置は前の結果の要素を指すので、差し替えたら捨てる（改訂 18）。
            view.selection.reset();
            adopt_table_scrolls(view.document->tables);
            changed = true;
            continue;
        }
        // 差し替わるまで前の結果を出したまま、1 行だけ添える（決定 6）。
        switch (outcome.result.error())
        {
        case core::MarkdownFailure::stopped:
            continue;
        case core::MarkdownFailure::too_large:
            view.notice = ui_notice(core::UiMessage::notice_preview_too_large,
                                    {core::binary_size_text(core::preview_byte_limit)});
            break;
        case core::MarkdownFailure::parser_rejected:
            view.notice = ui_notice(core::UiMessage::notice_preview_parse_failed);
            break;
        case core::MarkdownFailure::insufficient_memory:
            view.notice = ui_notice(core::UiMessage::notice_preview_out_of_memory);
            break;
        }
        changed = true;
    }
    if (changed)
    {
        state_ = state_.with_shown_preview(std::move(view));
    }
    // 新しい結果の見える範囲の画像を頼む（ほかの合図では何も変わらず、写さずに戻る）。
    request_preview_images();
}

// 見える範囲は錨の要素から「本文の見えている行の数 + 1」個の要素（要素は 1 行以上の高さなので、枠に
// 見える要素はこの中にある・追補 50）。範囲の中の waiting を錨に近い順に 1 つ頼み（口に頼み中があれ
// ば頼まない・追補 51）、範囲の外の evicted を waiting に戻す。何も変わらなければ状態を写さない。
void EditorController::request_preview_images()
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr || preview->document == nullptr || preview->images == nullptr)
    {
        return;
    }
    const core::MarkdownDocument &document = *preview->document;
    const ScrollState &scroll = settled_scroll();
    const core::Offset anchor =
        preview->follows ? state_.text().line_start(scroll.first_visible) : preview->anchor;
    const std::size_t first = preview_anchored_block(
        document, anchor, preview->follows ? std::nullopt : preview->anchor_block);
    const PreviewImageWindow window{first,
                                    first + std::max<std::size_t>(scroll.visible_lines, 1U) + 1U};
    const bool idle = !preview_image_pending_.has_value();
    if (!preview->images->wants(document, window, idle))
    {
        return;
    }
    PreviewView view = *preview;
    auto images = std::make_shared<PreviewImages>(*preview->images);
    auto request = images->claim(document, window, idle, preview_image_tickets_);
    view.images = std::move(images);
    state_ = state_.with_shown_preview(std::move(view));
    if (request.has_value())
    {
        preview_image_pending_ = request.value().ticket;
        ports_.images.request(std::move(request).value());
    }
}

std::vector<ImageOutcome> EditorController::take_preview_images()
{
    std::vector<ImageOutcome> outcomes = ports_.images.collect();
    const bool settled = std::ranges::any_of(outcomes, [this](const ImageOutcome &outcome)
                                             { return outcome.ticket == preview_image_pending_; });
    if (settled)
    {
        preview_image_pending_.reset();
    }
    return outcomes;
}

// 待っている券の結果だけを置き、次の 1 つを頼む（追補 50・51）。プレビューが閉じていれば口を呼ばな
// い（決定 10 と同じ・開くときに残りを捨てる）。文書が替わった後に届いた前の文書の券の結果は、画像
// の状態に待っている券が無いので捨てる（頼み中は解いて次を頼む）。
void EditorController::collect_preview_images()
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    std::vector<ImageOutcome> outcomes = take_preview_images();
    if (outcomes.empty())
    {
        return;
    }
    if (preview->images != nullptr)
    {
        auto images = std::make_shared<PreviewImages>(*preview->images);
        bool changed = false;
        for (ImageOutcome &outcome : outcomes)
        {
            changed = images->received(std::move(outcome)) || changed;
        }
        if (changed)
        {
            PreviewView view = *preview;
            view.images = std::move(images);
            state_ = state_.with_shown_preview(std::move(view));
        }
    }
    request_preview_images();
}

ScrollState EditorController::framed_scroll()
{
    // frame の入口で見せる設定の覚えを合わせる（ADR 0150 の 2026-12-01 の追補の決定 1・R19 の
    // R2）。
    refresh_preview();
    const ScrollState scroll = settled_scroll();
    follow_preview_on_scroll(scroll.first_visible);
    return scroll;
}

void EditorController::follow_preview_on_scroll(core::LineNumber first_visible)
{
    const auto previous = std::exchange(preview_body_top_, first_visible);
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr || preview->follows || !previous.has_value() ||
        previous.value() == first_visible)
    {
        return;
    }
    PreviewView view = *preview;
    view.follows = true;
    view.nudge = 0.0F;
    view.pending = 0;
    view.anchor_block.reset();
    state_ = state_.with_shown_preview(std::move(view));
}

// ---------------------------------------------------------------- 全面プレビュー（ADR 0155 の改訂
// 15〜17）

void EditorController::accept(const SetPreviewPlacement &intent)
{
    place_preview(intent.placement);
}

// 見せ方の遷移の 1 本（改訂 15・16）。off → full は開くと同じく残りを捨てて即時に頼む（決定
// 3・9）。 side ↔ full は PreviewView を移すだけで、券・錨・追従はそのまま（頼み直さない）。
void EditorController::place_preview(PreviewPlacement placement)
{
    const PreviewPlacement now = state_.preview_placement();
    if (now == placement)
    {
        return;
    }
    drop_table_pointer();
    switch (placement)
    {
    case PreviewPlacement::off:
        if (now == PreviewPlacement::full)
        {
            leave_full_preview(PreviewPlacement::off);
            return;
        }
        state_ = state_.without_split();
        return;
    case PreviewPlacement::side:
        if (now == PreviewPlacement::full)
        {
            leave_full_preview(PreviewPlacement::side);
            return;
        }
        open_side_preview();
        return;
    case PreviewPlacement::full:
        break;
    }
    if (now == PreviewPlacement::side)
    {
        state_ = state_.with_full_preview(PreviewView{});
        return;
    }
    static_cast<void>(ports_.markdown.collect());
    static_cast<void>(take_preview_images());
    settle_follow();
    state_ = state_.with_full_preview(PreviewView{});
    request_preview(true);
}

// 全面をやめる（改訂 16・17）。本文の見える位置を錨の行に揃える（キャレットは動かさない）。
void EditorController::leave_full_preview(PreviewPlacement placement)
{
    if (state_.full_preview() == nullptr)
    {
        return;
    }
    // 全面の Esc（place_preview を通らない道）も同じ 1 本で捨てる（#1884 の再確認 L-a）。
    drop_table_pointer();
    const PreviewView *full = state_.full_preview();
    const core::TextBuffer &text = state_.text();
    const ScrollState scroll = settled_scroll();
    const core::Offset anchor =
        full->follows ? text.line_start(scroll.first_visible) : full->anchor;
    const core::LineNumber line = text.position_of(anchor).line;
    preview_vim_g_ = false;
    state_ = state_.without_full_preview(placement);
    state_ = state_.with_scroll(ScrollState{line, scroll.visible_lines, 0, scroll.horizontal});
    clamp_scroll();
}

// `:preview full|side|off` は見せ方を置き、どの形も今の見せ方を 1 行で知らせる（改訂 16）。
void EditorController::answer_preview(core::ExPreviewRequest request)
{
    switch (request)
    {
    case core::ExPreviewRequest::full:
        place_preview(PreviewPlacement::full);
        break;
    case core::ExPreviewRequest::side:
        place_preview(PreviewPlacement::side);
        break;
    case core::ExPreviewRequest::off:
        place_preview(PreviewPlacement::off);
        break;
    case core::ExPreviewRequest::show:
        break;
    }
    std::string_view shown = "preview=off";
    switch (state_.preview_placement())
    {
    case PreviewPlacement::off:
        break;
    case PreviewPlacement::side:
        shown = "preview=side";
        break;
    case PreviewPlacement::full:
        shown = "preview=full";
        break;
    }
    state_ = state_.with_command_message(core::DisplayText::parse(shown).value());
}

// 全面の間の振り分けの入口（改訂 17）。入力行（`:`・検索・Ctrl+P の面）とエクスプローラーの焦点の
// 間は今までどおり写す。Vim の `g` の待ちは次の鍵だけが受ける（合図では消えない）。
bool EditorController::route_full_preview(const EditorIntent &intent)
{
    if (state_.full_preview() == nullptr || state_.command_input().has_value() ||
        explorer_focused())
    {
        return false;
    }
    const auto *press = std::get_if<VimKeyPress>(&intent);
    if (preview_vim_g_ && press != nullptr)
    {
        preview_vim_g_ = false;
        finish_vim_g(*press);
        return true;
    }
    const auto route = preview_full_route(intent, state_.mode(), state_.vim().mode);
    if (route == PreviewFullRoute::pass)
    {
        return false;
    }
    run_full_preview_route(route, intent);
    return true;
}

// `g` の次の鍵（改訂 17）。`gg` は先頭、`gt` `gT` はタブの行き先（engine の道・帯の位置の順・
// ADR 0057）、ほかは本文に届かない。
void EditorController::finish_vim_g(const VimKeyPress &press)
{
    const auto *character = std::get_if<core::VimCharacter>(&press.key);
    const char32_t code = character == nullptr ? U'\0' : character->code;
    if (code == U'g')
    {
        anchor_preview_at(core::LineNumber{1});
        return;
    }
    if (code == U't' || code == U'T')
    {
        accept(VimKeyPress{core::VimKey{core::VimCharacter{U'g'}}});
        accept(press);
        return;
    }
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_preview_full_read_only));
}

void EditorController::run_full_preview_route(PreviewFullRoute route, const EditorIntent &intent)
{
    const auto page =
        static_cast<std::int64_t>(std::max<std::size_t>(state_.scroll().visible_lines, 1));
    const auto lines = static_cast<std::int64_t>(state_.vim_text().line_count());
    switch (route)
    {
    case PreviewFullRoute::pass:
    case PreviewFullRoute::ignore:
        return;
    case PreviewFullRoute::select:
        select_preview(intent);
        return;
    case PreviewFullRoute::select_all:
        select_all_preview();
        return;
    case PreviewFullRoute::copy:
        copy_preview_selection();
        return;
    case PreviewFullRoute::leave:
        leave_full_preview(state_.full_preview_return());
        return;
    case PreviewFullRoute::line_down:
        scroll_preview(1);
        return;
    case PreviewFullRoute::line_up:
        scroll_preview(-1);
        return;
    case PreviewFullRoute::half_down:
        scroll_preview(std::max<std::int64_t>(page / 2, 1));
        return;
    case PreviewFullRoute::half_up:
        scroll_preview(-std::max<std::int64_t>(page / 2, 1));
        return;
    case PreviewFullRoute::page_down:
        scroll_preview(page);
        return;
    case PreviewFullRoute::page_up:
        scroll_preview(-page);
        return;
    case PreviewFullRoute::top:
        anchor_preview_at(core::LineNumber{1});
        return;
    case PreviewFullRoute::bottom:
        anchor_preview_at(core::LineNumber{static_cast<std::size_t>(lines)});
        return;
    case PreviewFullRoute::wheel:
        scroll_preview(wheel_lines(intent));
        return;
    case PreviewFullRoute::vim_g:
        preview_vim_g_ = true;
        return;
    case PreviewFullRoute::task:
        toggle_caret_task();
        return;
    case PreviewFullRoute::refuse:
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_preview_full_read_only));
        return;
    }
    std::unreachable();
}

// 送りの量を足し、追従をやめる（決定 7 の 2026-11-20 の追補・#1894）。側の ScrollPane と全面の鍵と
// ホイールが共用する。錨は動かさず、要素の高さを知っている ui が (錨の要素, nudge + pending × 行の
// 送り) を畳んで PreviewScrollSettled で返す。追従中から送り始めるときは、本文の先頭行の行頭を錨に
// して nudge を 0 にしてから足す（今までと同じ起点）。
void EditorController::scroll_preview(std::int64_t lines)
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    // 要素の無い文書（まだ結果が無い・空の Markdown）は畳む先が無いので積まない（レビュー R1）。
    if (preview->document == nullptr || preview->document->blocks.empty())
    {
        return;
    }
    PreviewView view = *preview;
    const core::LineNumber top = settled_scroll().first_visible;
    if (view.follows)
    {
        view.anchor = state_.text().line_start(top);
        view.nudge = 0.0F;
        view.pending = 0;
        view.anchor_block.reset();
    }
    view.pending += lines;
    view.follows = false;
    state_ = state_.with_shown_preview(std::move(view));
    preview_body_top_ = top;
}

void EditorController::anchor_preview_at(core::LineNumber line)
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr)
    {
        return;
    }
    PreviewView view = *preview;
    const core::TextBuffer &text = state_.text();
    const auto last = std::max<std::size_t>(state_.vim_text().line_count(), 1);
    view.anchor = text.line_start(core::LineNumber{std::clamp<std::size_t>(line.value, 1, last)});
    view.nudge = 0.0F;
    view.pending = 0;
    view.anchor_block.reset();
    view.follows = false;
    state_ = state_.with_shown_preview(std::move(view));
    preview_body_top_ = settled_scroll().first_visible;
    request_preview_images();
}

// ui が畳んだ送りを受ける（#1894）。錨は要素の source_begin で、囲みのコードは枠の上端に掛かる行の
// 行頭へ写す（同じ要素の中に限る・全面を閉じるときの本文の揃え）。送りの量は畳んだ分だけ引き、
// 間に来た送りを残す。追従に戻っていれば（本文が送られた）古い答えなので捨てる。
void EditorController::accept(const PreviewScrollSettled &intent)
{
    const PreviewView *preview = state_.shown_preview();
    if (preview == nullptr || preview->follows)
    {
        return;
    }
    PreviewView view = *preview;
    const core::TextBuffer &text = state_.text();
    core::Offset anchor{std::min(intent.anchor.value, text.size_bytes())};
    const bool held = view.document != nullptr && intent.block < view.document->blocks.size();
    if (intent.lines > 0 && held)
    {
        const auto line = text.position_of(anchor).line.value + intent.lines;
        const auto last = std::max<std::size_t>(state_.vim_text().line_count(), 1);
        const core::Offset inside = text.line_start(core::LineNumber{std::min(line, last)});
        if (core::preview_anchor_block(*view.document, inside) == intent.block)
        {
            anchor = inside;
        }
    }
    view.anchor = anchor;
    view.anchor_block = held ? std::optional<std::size_t>{intent.block} : std::nullopt;
    view.nudge = intent.nudge;
    view.pending -= intent.consumed;
    state_ = state_.with_shown_preview(std::move(view));
    request_preview_images();
}

// 全面の通常モードの Space（追補 25）。選択が無く、キャレットの行にタスクの項があれば、その印を
// 切り替える（チェックボックスのクリックと同じ道）。無ければ 1 行知らせる。
void EditorController::toggle_caret_task()
{
    const PreviewView *preview = state_.shown_preview();
    const auto selection = state_.selection();
    // 全面の選択がある間の Space も本文に届かない鍵（追補 25 の「選択の無いとき」）。
    const bool selected =
        preview != nullptr && preview->document != nullptr && preview->selection.has_value() &&
        core::preview_selection_range(*preview->document, preview->selection.value()).has_value();
    if (preview == nullptr || preview->document == nullptr || selection.anchor != selection.caret ||
        selected)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_preview_full_read_only));
        return;
    }
    const core::TextBuffer &text = state_.text();
    const core::LineNumber line = text.position_of(selection.caret).line;
    const core::Offset begin = text.line_start(line);
    const auto &blocks = preview->document->blocks;
    const auto first =
        std::ranges::lower_bound(blocks, begin.value, {}, [](const core::PreviewBlock &block)
                                 { return block.source_begin.value; });
    for (auto at = first; at != blocks.end() && text.position_of(at->source_begin).line == line;
         ++at)
    {
        if (at->task.has_value())
        {
            accept(TogglePreviewTask{static_cast<std::size_t>(std::distance(blocks.begin(), at))});
            return;
        }
    }
    state_ = state_.with_command_message(ui_notice(core::UiMessage::notice_preview_no_task));
}

// ---------------------------------------------------------------- 全面の選択（ADR 0155 の改訂 18）

// 全面の間は route_full_preview が select_preview へ渡す。ここに来るのは全面でないときだけで、
// 何もしない。
void EditorController::accept(const PointPreview &) {}

// 動く端を動かす選択。届くのは preview_full_route が select と決めた意図だけ（Shift+矢印の
// MoveCaret と全面のマウスの PointPreview）。全部の選択とコピーは別の行き先（select_all・copy）。
void EditorController::select_preview(const EditorIntent &intent)
{
    if (const auto *move = std::get_if<MoveCaret>(&intent); move != nullptr)
    {
        move_preview_selection(move->motion);
        return;
    }
    if (const auto *point = std::get_if<PointPreview>(&intent); point != nullptr)
    {
        point_preview_selection(*point);
    }
}

// 押した点に空の選択を置く・ドラッグで動く端をそこへ（選び始めた端は保つ）。
void EditorController::point_preview_selection(const PointPreview &intent)
{
    const PreviewView *full = state_.full_preview();
    if (full == nullptr || full->document == nullptr)
    {
        return;
    }
    PreviewView view = *full;
    const auto at = core::preview_point_clamped(*view.document, intent.point);
    const bool extend =
        intent.anchoring == core::SelectionAnchoring::extend && view.selection.has_value();
    view.selection = core::preview_selection_of(
        extend ? core::preview_selection_origin(view.selection.value()) : at, at);
    state_ = state_.with_shown_preview(std::move(view));
}

// Shift+矢印。選択が無ければ枠の上端の要素（錨の要素）の頭から選び始める。
void EditorController::move_preview_selection(core::CaretMotion motion)
{
    const PreviewView *full = state_.full_preview();
    if (full == nullptr || full->document == nullptr)
    {
        return;
    }
    PreviewView view = *full;
    const core::MarkdownDocument &document = *view.document;
    const core::Offset anchor =
        view.follows ? state_.text().line_start(settled_scroll().first_visible) : view.anchor;
    const core::PreviewPoint top{
        preview_anchored_block(document, anchor, view.follows ? std::nullopt : view.anchor_block),
        0};
    const core::PreviewPoint origin =
        view.selection.has_value() ? core::preview_selection_origin(view.selection.value()) : top;
    const core::PreviewPoint head =
        view.selection.has_value() ? core::preview_selection_head(view.selection.value()) : top;
    view.selection =
        core::preview_selection_of(origin, core::preview_point_moved(document, head, motion));
    state_ = state_.with_shown_preview(std::move(view));
}

void EditorController::select_all_preview()
{
    const PreviewView *full = state_.full_preview();
    if (full == nullptr || full->document == nullptr)
    {
        return;
    }
    PreviewView view = *full;
    view.selection = core::preview_selection_all(*view.document);
    state_ = state_.with_shown_preview(std::move(view));
}

// 見えている文字を文書の改行の形で置く（ADR 0051 の規則・Ctrl+C と同じ）。選択が無ければ何も
// しない。置けなければ clipboard_written が 1 行知らせる（ADR 0134）。
void EditorController::copy_preview_selection()
{
    const PreviewView *full = state_.full_preview();
    if (full == nullptr || full->document == nullptr || !full->selection.has_value())
    {
        return;
    }
    const std::string text = core::preview_selection_text(*full->document, full->selection.value());
    if (text.empty())
    {
        return;
    }
    static_cast<void>(clipboard_written(
        detail::with_document_newlines(text, core::newline_of(state_.line_ending()))));
}
// ---------------------------------------------------------------- 表の横の送り（#1883・D107）

// 送りの量を決めるのは手の動きごとにここの 1 か所。範囲の外の表（再解析で消えた表）は送らない。
// つかみは press のつまみの上で始まり、release・つまみの外の押し・ほかの表の押しで終わる。
// 縦の錨・追従・選択は動かさない。送りの量が変わらなくても描き直す（入口の forget_unkept_marks と
// begin_intent が閉じた札・メニュー・補完の面・知らせを画面から消すため・#1884 の再確認 M-b）。
void EditorController::accept(const ScrollPreviewTable &intent)
{
    const PreviewView *preview = state_.shown_preview();
    // 指す先は状態を写すまでなので、表の数を先に読む。
    const std::size_t tables =
        preview == nullptr || preview->document == nullptr ? 0 : preview->document->tables;
    const auto grip = state_.table_grip();
    // つかみを終えるのは押しと離しだけ（つかんだ間のホイールとほかの表への動きで切らない）。
    if (intent.gesture == PreviewTableGesture::press ||
        intent.gesture == PreviewTableGesture::release)
    {
        state_ = state_.with_table_grip(std::nullopt);
    }
    if (intent.table >= tables || intent.gesture == PreviewTableGesture::release ||
        !core::preview_table_wide(intent.span))
    {
        return;
    }
    const auto from = core::preview_table_scroll_clamped(
        table_scroll_of(state_.table_scrolls(), intent.table), intent.span);
    const auto moved = table_scroll_moved(intent, from, grip);
    if (!moved.has_value())
    {
        return;
    }
    const auto next = moved.value();
    state_ = state_.with_table_scrolls(
        table_scroll_set(state_.table_scrolls(), tables, intent.table, next));
}

// 見せ方が替わると描く枠が替わるので、つかみと載せた棒を捨てる（送りの量は文書の値で残す・
// #1884 のレビュー L4）。見せ方を替える place_preview と全面の Esc の leave_full_preview が呼ぶ。
void EditorController::drop_table_pointer()
{
    state_ = state_.with_table_grip(std::nullopt).with_table_hovered(std::nullopt);
}

// 結果の差し替え（#1883）。表の横の送りは表の数が同じなら残し、違えば捨てる（通し番号で引く）。
// つかみと載せた棒も、表の数が同じなら同じ表を指すので残し、違えば捨てる（#1884 のレビュー L1）。
void EditorController::adopt_table_scrolls(std::size_t tables)
{
    if (state_.table_scrolls().tables == tables)
    {
        return;
    }
    state_ = state_.with_table_scrolls(table_scrolls_for(state_.table_scrolls(), tables))
                 .with_table_grip(std::nullopt)
                 .with_table_hovered(std::nullopt);
}

// 手の動き intent の後の送りの量（送りの前は from・つかみは grip）。press のつまみの上はつかみを
// 置く。つかんでいない表の drag は何もしない（nullopt）。
std::optional<std::int32_t>
EditorController::table_scroll_moved(const ScrollPreviewTable &intent, std::int32_t from,
                                     const std::optional<PreviewTableGrip> &grip)
{
    // 押した点の場所（press のときだけ使う）。
    const auto part = core::preview_table_bar_part(from, intent.at, intent.span);
    switch (intent.gesture)
    {
    case PreviewTableGesture::wheel:
        return core::preview_table_scroll_clamped(from + intent.at, intent.span);
    case PreviewTableGesture::press:
        if (part == core::PreviewTableBarPart::thumb)
        {
            state_ = state_.with_table_grip(PreviewTableGrip{intent.table, intent.at, from});
        }
        return core::preview_table_scroll_paged(from, part, intent.span);
    case PreviewTableGesture::drag:
        if (!grip.has_value() || grip.value().table != intent.table)
        {
            return std::nullopt;
        }
        return core::preview_table_scroll_dragged(grip.value().offset,
                                                  intent.at - grip.value().pointer, intent.span);
    case PreviewTableGesture::release:
        return std::nullopt;
    }
    std::unreachable();
}

void EditorController::accept(const HoverPreviewTable &intent)
{
    if (state_.table_hovered() == intent.table)
    {
        repaint_ = false;
        return;
    }
    state_ = state_.with_table_hovered(intent.table);
}

std::optional<std::size_t> EditorController::preview_table_hovered() const noexcept
{
    return state_.table_hovered();
}

std::optional<std::size_t> EditorController::preview_table_lit() const
{
    const auto &grip = state_.table_grip();
    return grip.has_value() ? std::optional(grip.value().table) : state_.table_hovered();
}
} // namespace nenenib::application
