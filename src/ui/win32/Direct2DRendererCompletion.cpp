// 補完の面の描画と当たり（ADR 0169 の決定 4・ADR 0190 の決定 5）。Direct2DRenderer.cpp の長さの
// 上限（CNF-014）のため翻訳単位を分けた。
#include "Direct2DRenderer.hpp"

#include "CompletionFace.hpp"
#include "CompletionFaceRequest.hpp"
#include "CompletionNote.hpp"
#include "CompletionPainter.hpp"
#include "CompletionView.hpp"
#include "ContextMenuText.hpp"
#include "EditorFrame.hpp"
#include "EditorSettings.hpp"
#include "LayoutRect.hpp"
#include "Theme.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <utility>

namespace nenenib::ui::win32
{
// 点の下の候補（今の接頭辞に当たる候補の中の位置・表示値の first + 行）。面を描いていなければ無し。
std::optional<std::size_t> Direct2DRenderer::completion_row_at(std::int32_t x, std::int32_t y) const
{
    if (!completion_layout_.has_value())
    {
        return std::nullopt;
    }
    const auto row = core::completion_face_hit(completion_layout_.value().first, x, y);
    return row.has_value() ? std::optional{completion_layout_.value().second + row.value()}
                           : std::nullopt;
}

bool Direct2DRenderer::completion_covers(std::int32_t x, std::int32_t y) const
{
    return (completion_layout_.has_value() &&
            core::contains(completion_layout_.value().first.panel, x, y)) ||
           completion_note_covers(x, y);
}

bool Direct2DRenderer::completion_note_covers(std::int32_t x, std::int32_t y) const
{
    return completion_note_.has_value() && core::contains(completion_note_.value(), x, y);
}

// 補完の面が出ている frame の語の頭（面の origin_column）の
// x（#2268）。キャレットと同じ行の字組みを 縦棒のキャレットと同じ caret_box
// で引く（字の頭・leading）。
void Direct2DRenderer::see_completion_origin(const application::EditorFrame &frame,
                                             IDWriteTextLayout *text, const core::LayoutRect &area,
                                             const application::LineView &shown)
{
    if (!frame.completion.has_value())
    {
        return;
    }
    const application::CaretView origin{
        .position = core::TextPosition{.line = frame.caret.position.line,
                                       .column = frame.completion.value().origin_column},
        .shape = core::CaretShape::bar,
        .affinity = core::CaretAffinity::leading};
    const auto box = caret_box(origin, text, area, shown);
    if (box.has_value())
    {
        completion_origin_x_ = static_cast<std::int32_t>(box.value().left);
    }
}

// 面はキャレットの下（入らなければ上）。選んでいる行に説明があれば、面の右（入らなければ面の
// キャレットと反対の側）に説明の欄を描く（#2337）。キャレットの矩形はこの frame
// の本文を描いたときの値で、 面の左端は面が出たとき（通し番号が変わったとき）の語の頭の x
// に留める（打っている間に面を横へ 動かさない）。語の頭は手で開いた面・trigger
// の面・打ち始めの面のどれも面の origin（trigger の面は trigger
// の字の直後）で、答えが届いた時のキャレットに依らない（#2268）。語の頭を本文の字組みで
// 測れない道（格子・IME の差し込み行）はキャレットの左。bounds
// は帯とステータスバーを除いた本文の面。描いた配置は当たりのために覚える （描画と当たりが同じ
// core::completion_face_layout）。
void Direct2DRenderer::draw_completion(const application::EditorFrame &frame,
                                       const core::LayoutRect &bounds)
{
    if (!frame.completion.has_value())
    {
        // 閉じたら文字組みと配置と左端の覚えを捨てる（右クリックのメニューと同じ）。
        completion_layouts_.clear();
        completion_anchor_.reset();
        completion_layout_.reset();
        completion_note_.reset();
        completion_origin_x_.reset();
        return;
    }
    const auto &view = frame.completion.value();
    if (!completion_anchor_.has_value() || completion_anchor_.value().first != view.session)
    {
        completion_anchor_ = std::pair{
            view.session,
            completion_origin_x_.value_or(static_cast<std::int32_t>(caret_rectangle_.left))};
    }
    completion_origin_x_.reset();
    const core::LayoutRect caret{caret_rectangle_.left, caret_rectangle_.top,
                                 caret_rectangle_.right, caret_rectangle_.bottom};
    // 当たった字と署名の色は文字組みに置く brush（描画先とテーマに合わせる・#2337）。
    std::ignore = completion_layouts_.prepare(
        *context_.Get(), core::selected_theme(frame.settings, frame.appearance), frame.language);
    CompletionPainter painter(
        *context_.Get(), *brush_.Get(),
        ContextMenuText{formats_.factory.Get(), formats_.command.Get(), formats_.key.Get(), dpi_},
        completion_layouts_);
    const auto layout = core::completion_face_layout(core::CompletionFaceRequest{
        caret, completion_anchor_.value().second, bounds, view.rows.size(), view.selected,
        view.detailed, dpi_, painter.kind_width()});
    completion_layout_ = std::pair{layout, view.first};
    painter.paint(view, layout, frame.palette, frame.body);
    // 説明の欄（#2337）。置き場は core::completion_note_layout の 1 本で、入らなければ出さない。
    completion_note_.reset();
    const auto note =
        view.note != nullptr ? core::completion_note_layout(layout, bounds) : std::nullopt;
    if (note.has_value())
    {
        completion_note_ = painter.paint_note(view.note, note.value(), frame.palette);
    }
}
} // namespace nenenib::ui::win32
