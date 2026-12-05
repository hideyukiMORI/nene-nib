#pragma once
#include "BodyColors.hpp"
#include "BodyGlyphRun.hpp"
#include "BodyTextLayout.hpp"
#include "BodyTextLayouts.hpp"
#include "CaretAffinity.hpp"
#include "GlyphPieces.hpp"
#include "LayoutRect.hpp"
#include "RenderFailure.hpp"
#include "ReplacedTint.hpp"
#include "ReplacedTints.hpp"
#include "TextLayoutPoint.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <d2d1.h>
#include <dwrite.h>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nenenib::ui::win32
{
// 本文の layout を保持した字形で描く経路（ADR 0073）と、その上に範囲の字を描き直す経路
// （tint_runs と置き換えの draw_replaced・ADR 0040 の決定 4・#531）を 1 つに持つ。
// Target は製品では Direct2DRenderer の device context（ID2D1RenderTarget）で、tests/ui は
// 描画の呼び出しを数える替え玉を渡す（#531）。Layouts は BodyTextLayouts の glyphs_of を持つ
// 文字組みで、格子の GridRowPainter も字形を描くときはこの経路を借りる（ADR 0140 の決定 5・#569）。
// 色は呼び手が brush に置いてから呼ぶ。
template <typename Target, typename Layouts = BodyTextLayouts> class BodyTextPainter final
{
  public:
    BodyTextPainter(Target &target, ID2D1Brush *brush, Layouts &layouts,
                    std::optional<RenderFailure> &failure)
        : target_(target), brush_(brush), layouts_(layouts), failure_(failure)
    {
    }
    // 本文を描いている間の描く範囲の縦（本文の上端・下端の物理画素）。外では限りなし（#528）。
    void set_rows(std::int32_t top, std::int32_t bottom) noexcept
    {
        top_ = top;
        bottom_ = bottom;
    }
    // 行の layout の保持した字形。描く範囲の縦横は draw_body_text と同じ（#528）。
    [[nodiscard]] const BodyTextLayout *glyph_entry(IDWriteTextLayout *text,
                                                    const core::LayoutRect &area)
    {
        const auto left =
            std::max(static_cast<float>(core::width_of(area)) - text->GetMaxWidth(), 0.0F);
        const auto [top, bottom] = drawn_rows(area);
        return layouts_.glyphs_of(text, left, top, bottom);
    }
    // 保持した字形で描いた画素が DrawTextLayout と一致するのは、
    // 次の 3 つがそろうときだけ（ADR 0073）。
    // (1) 描画先の DPI が core::reference_dpi（96）で、collector の GetPixelsPerDip が 1。
    // (2) 描画先の変換が恒等で、collector の GetCurrentTransform も恒等。
    // (3) 行の原点 area.left / area.top が整数の画素。
    // どれかを変えるときは字形の保持をやめるか、collector の答えを同じ値から出す。
    // tests/ui が (1) と (2) の collector 側の値を確かめる。
    // 保持の run は文字の位置・cluster・advance も持ち、置き換えの描画は本文と同じ鍵
    // （left / top / bottom）の entry を引く（#531）。
    void draw_body_text(IDWriteTextLayout *text, const core::LayoutRect &area,
                        D2D1_DRAW_TEXT_OPTIONS options)
    {
        const auto *entry = glyph_entry(text, area);
        const auto origin =
            D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top));
        if (entry == nullptr || !entry->glyphs_ready)
        {
            target_.PushAxisAlignedClip(to_clip(area), D2D1_ANTIALIAS_MODE_ALIASED);
            target_.DrawTextLayout(origin, text, brush_, D2D1_DRAW_TEXT_OPTIONS_NONE);
            target_.PopAxisAlignedClip();
            return;
        }
        if (options == D2D1_DRAW_TEXT_OPTIONS_CLIP)
        {
            target_.PushAxisAlignedClip(to_clip(area), D2D1_ANTIALIAS_MODE_ALIASED);
        }
        draw_glyph_runs(entry->glyphs, origin);
        if (options == D2D1_DRAW_TEXT_OPTIONS_CLIP)
        {
            target_.PopAxisAlignedClip();
        }
    }
    // 構文の色つきの本文（ADR 0156 の決定 11・12）。区間の切り抜きは draw_body_text の既定と同じく
    // 行の領域（D2D1_DRAW_TEXT_OPTIONS_CLIP）。保持した字形がある行は run を区間の境で切って部分
    // run ごとに色を置いて描き、区間の外は colors.plain。保持できない行は plain で layout を 1
    // 回描き、区間ごとに HitTestTextRange の矩形で 切り抜いて layout を描き直す（tint_runs
    // と同じ道・遅いが正しい）。paint(D2D1_COLOR_F) は 呼び手の brush の色を置き換える（brush
    // を作らない）。描いた後の brush の色は決めない。
    template <typename Paint>
    void draw_colored_body_text(IDWriteTextLayout *text, const core::LayoutRect &area,
                                const BodyColors &colors, Paint &&paint)
    {
        const auto *entry = glyph_entry(text, area);
        if (entry == nullptr || !entry->glyphs_ready)
        {
            paint(colors.plain);
            draw_body_text(text, area, D2D1_DRAW_TEXT_OPTIONS_CLIP);
            for (const auto &span : colors.runs)
            {
                paint(span.color);
                tint_runs(text, area, span.range);
            }
            return;
        }
        const auto origin =
            D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top));
        target_.PushAxisAlignedClip(to_clip(area), D2D1_ANTIALIAS_MODE_ALIASED);
        for (const auto &stored : entry->glyphs)
        {
            draw_pieces(stored, origin, glyph_pieces(stored, colors.runs, colors.plain), paint);
        }
        target_.PopAxisAlignedClip();
    }
    // 折り返し・双方向の全矩形。固定数の上限で選択やIMEの下線を切らない。
    [[nodiscard]] std::vector<DWRITE_HIT_TEST_METRICS>
    runs_of(IDWriteTextLayout *text, const core::LayoutRect &area, DWRITE_TEXT_RANGE range)
    {
        if (range.length == 0)
        {
            return {};
        }
        UINT32 count = 0;
        const auto result =
            text->HitTestTextRange(range.startPosition, range.length, static_cast<float>(area.left),
                                   static_cast<float>(area.top), nullptr, 0, &count);
        if (FAILED(result) && result != E_NOT_SUFFICIENT_BUFFER)
        {
            failure_ = RenderFailure::directwrite;
            return {};
        }
        std::vector<DWRITE_HIT_TEST_METRICS> runs(count);
        if (FAILED(text->HitTestTextRange(
                range.startPosition, range.length, static_cast<float>(area.left),
                static_cast<float>(area.top), runs.data(), count, &count)))
        {
            failure_ = RenderFailure::directwrite;
            return {};
        }
        runs.resize(count);
        return runs;
    }
    // 範囲の当たり矩形を内側 stroke の枠で囲む。検索の現在の当たり（ADR 0037 の
    // 決定 5）と matchparen の相手の括弧（ADR 0164 の決定 4）。色は呼び手が置く。
    void outline_runs(IDWriteTextLayout *text, const core::LayoutRect &area,
                      DWRITE_TEXT_RANGE range, float stroke)
    {
        const float inset = stroke / 2.0F;
        for (const auto &run : runs_of(text, area, range))
        {
            target_.DrawRectangle(D2D1::RectF(run.left + inset, run.top + inset,
                                              run.left + run.width - inset,
                                              run.top + run.height - inset),
                                  brush_, stroke);
        }
    }
    // 範囲の字だけを描き直す。範囲の当たり矩形ごとに、その切り抜きの中に行の layout
    // をもう一度通す。
    void tint_runs(IDWriteTextLayout *text, const core::LayoutRect &area, DWRITE_TEXT_RANGE range)
    {
        for (const auto &run : runs_of(text, area, range))
        {
            target_.PushAxisAlignedClip(
                D2D1::RectF(run.left, run.top, run.left + run.width, run.top + run.height),
                D2D1_ANTIALIAS_MODE_ALIASED);
            draw_body_text(text, area, D2D1_DRAW_TEXT_OPTIONS_NONE);
            target_.PopAxisAlignedClip();
        }
    }
    // 置き換えた文字（`^M`・`<200b>`）の描き直し（ADR 0040 の決定 4）。ranges は描いた layout の
    // UTF-16 の範囲で前から順。切り抜きは保持した字形 run から引き、交わる run だけを描く（#531）。
    // 範囲ごとに tint_runs（HitTestTextRange と行の全 run）を通すと置き換えの数 × 行の長さになり、
    // 1 行の長い文書で止まる。保持で位置を引けない行だけ tint_runs に戻る。
    void draw_replaced(IDWriteTextLayout *text, const core::LayoutRect &area,
                       std::span<const DWRITE_TEXT_RANGE> ranges)
    {
        const auto *entry = glyph_entry(text, area);
        const auto tints = glyph_tints(entry, text, ranges);
        if (!tints.has_value())
        {
            for (const auto &range : shown_ranges(text, area, ranges))
            {
                tint_runs(text, area, range);
            }
            return;
        }
        const auto origin =
            D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top));
        const std::span<const BodyGlyphRun> runs = entry->glyphs;
        for (const auto &tint : tints.value())
        {
            target_.PushAxisAlignedClip(
                D2D1::RectF(origin.x + tint.clip.left, origin.y + tint.clip.top,
                            origin.x + tint.clip.right, origin.y + tint.clip.bottom),
                D2D1_ANTIALIAS_MODE_ALIASED);
            draw_glyph_runs(runs.subspan(tint.first, tint.last - tint.first), origin);
            target_.PopAxisAlignedClip();
        }
    }

    // ゴーストテキスト（ADR 0200 の決定 3・#2137）。行の layout text の units（キャレット）の位置から、
    // 保持しない字組み ghost を 1 つ重ね、x が right より右の字を切る（本文の欄の右端）。色は呼び手が
    // 置く。位置を引けなければ偽。
    [[nodiscard]] bool draw_ghost(IDWriteTextLayout *text, const core::LayoutRect &area,
                                  UINT32 units, core::CaretAffinity affinity,
                                  IDWriteTextLayout *ghost, std::int32_t right)
    {
        const auto point = text_layout_point(text, units, affinity);
        if (!point)
        {
            return false;
        }
        const auto origin = D2D1::Point2F(static_cast<float>(area.left) + point.value().x,
                                          static_cast<float>(area.top) + point.value().y);
        target_.PushAxisAlignedClip(D2D1::RectF(origin.x, origin.y, static_cast<float>(right),
                                                origin.y + ghost->GetMaxHeight()),
                                    D2D1_ANTIALIAS_MODE_ALIASED);
        target_.DrawTextLayout(origin, ghost, brush_);
        target_.PopAxisAlignedClip();
        return true;
    }

  private:
    [[nodiscard]] static D2D1_RECT_F to_clip(const core::LayoutRect &area) noexcept
    {
        return D2D1::RectF(static_cast<float>(area.left), static_cast<float>(area.top),
                           static_cast<float>(area.right), static_cast<float>(area.bottom));
    }
    // 描く範囲の縦を layout の座標へ写す。行の全体が範囲に入るなら限りなしにして、
    // 普通の行の字形の保持を今までどおり使い回す（#528・ADR 0073 の保守的な除外に縦を足す）。
    [[nodiscard]] std::pair<float, float> drawn_rows(const core::LayoutRect &area) const noexcept
    {
        const auto from = static_cast<float>(top_) - static_cast<float>(area.top);
        const auto to = static_cast<float>(bottom_) - static_cast<float>(area.top);
        if (from <= 0 && to >= static_cast<float>(core::height_of(area)))
        {
            return {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::max()};
        }
        return {from, to};
    }
    // 1 つの run の部分窓を色ごとに描く。部分の原点は run の原点から前の送りを積んだ値。
    template <typename Paint>
    void draw_pieces(const BodyGlyphRun &stored, D2D1_POINT_2F origin,
                     std::span<const GlyphPiece> pieces, Paint &paint)
    {
        for (const auto &piece : pieces)
        {
            paint(piece.color);
            const DWRITE_GLYPH_RUN run = drawn_glyphs(stored, piece.first, piece.last);
            target_.DrawGlyphRun(drawn_origin(stored, origin, piece.first), &run, brush_,
                                 stored.measuring);
        }
    }
    void draw_glyph_runs(std::span<const BodyGlyphRun> runs, D2D1_POINT_2F origin)
    {
        for (const auto &stored : runs)
        {
            const DWRITE_GLYPH_RUN run = drawn_glyphs(stored);
            target_.DrawGlyphRun(drawn_origin(stored, origin), &run, brush_, stored.measuring);
        }
    }
    // 保持した字形から引いた置き換えの切り抜き。引けなければ nullopt（#531）。
    [[nodiscard]] static std::optional<std::vector<ReplacedTint>>
    glyph_tints(const BodyTextLayout *entry, IDWriteTextLayout *text,
                std::span<const DWRITE_TEXT_RANGE> ranges)
    {
        DWRITE_LINE_SPACING_METHOD method{};
        float spacing = 0;
        float baseline = 0;
        if (entry == nullptr || !entry->glyphs_ready ||
            FAILED(text->GetLineSpacing(&method, &spacing, &baseline)) ||
            method != DWRITE_LINE_SPACING_METHOD_UNIFORM)
        {
            return std::nullopt;
        }
        return replaced_tints(entry->glyphs, ranges, spacing);
    }
    // 保持で位置を引けない行（収集の棄却・右から左など）は HitTestTextRange に戻る。置き換えが
    // replaced_hit_test_limit 個を超える行では、見えている文字の範囲（描く範囲の左上と右下の
    // HitTestPoint）に重なる置き換えだけにする。HitTestTextRange 1 回は layout の大きさに比例する
    // ので、全部に呼ぶと置き換えの数 × 行の長さになる（#531）。上限までは今までどおり全部を描く。
    [[nodiscard]] std::vector<DWRITE_TEXT_RANGE>
    shown_ranges(IDWriteTextLayout *text, const core::LayoutRect &area,
                 std::span<const DWRITE_TEXT_RANGE> ranges)
    {
        if (ranges.size() <= replaced_hit_test_limit)
        {
            return {ranges.begin(), ranges.end()};
        }
        const auto left =
            std::max(static_cast<float>(core::width_of(area)) - text->GetMaxWidth(), 0.0F);
        const auto [top, bottom] = drawn_rows(area);
        BOOL trailing = FALSE;
        BOOL inside = FALSE;
        DWRITE_HIT_TEST_METRICS first{};
        DWRITE_HIT_TEST_METRICS last{};
        if (FAILED(text->HitTestPoint(left, std::max(top, 0.0F), &trailing, &inside, &first)) ||
            FAILED(text->HitTestPoint(left + text->GetMaxWidth(),
                                      std::min(bottom, static_cast<float>(core::height_of(area))),
                                      &trailing, &inside, &last)))
        {
            failure_ = RenderFailure::directwrite;
            return {};
        }
        std::vector<DWRITE_TEXT_RANGE> shown;
        for (const auto &range : ranges)
        {
            if (range.startPosition + range.length > first.textPosition &&
                range.startPosition <= last.textPosition + last.length)
            {
                shown.push_back(range);
            }
        }
        return shown;
    }
    // 1 行の置き換えが多いときだけ見えている範囲に絞る。普通の行（`^M` が数個）は今までどおり
    // 全部を描き、絵を変えない。1,000 は目安（未測定）で、1 行の HitTestTextRange 1,000 回の
    // 時間はまだ測っていない。
    static constexpr std::size_t replaced_hit_test_limit = 1000;

    Target &target_;
    ID2D1Brush *brush_;
    Layouts &layouts_;
    std::optional<RenderFailure> &failure_;
    std::int32_t top_ = std::numeric_limits<std::int32_t>::min();
    std::int32_t bottom_ = std::numeric_limits<std::int32_t>::max();
};
} // namespace nenenib::ui::win32
