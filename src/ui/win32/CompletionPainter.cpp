#include "CompletionPainter.hpp"

#include "CompletionFace.hpp"
#include "CompletionKinds.hpp"
#include "CompletionNote.hpp"
#include "CompletionNoteText.hpp"
#include "DevicePixels.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PaletteRowKey.hpp"
#include "PreviewBrushes.hpp"
#include "PreviewCodeColor.hpp"
#include "PreviewInk.hpp"
#include "Utf16.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace nenenib::ui::win32
{
namespace
{
constexpr float full_channel = 255.0F;
// 面と同じ角丸（Ctrl+P の面 10 DIP・選んだ行 6 DIP）と、選んだ行の地の左右の内側。
constexpr float panel_radius_dips = 10.0F;
constexpr float row_radius_dips = 6.0F;
constexpr std::int32_t row_inset_dips = 4;

[[nodiscard]] D2D1_COLOR_F to_color(core::RgbColor color) noexcept
{
    return D2D1::ColorF(static_cast<float>(color.red) / full_channel,
                        static_cast<float>(color.green) / full_channel,
                        static_cast<float>(color.blue) / full_channel, 1.0F);
}

[[nodiscard]] D2D1_RECT_F to_rect(const core::LayoutRect &area) noexcept
{
    return D2D1::RectF(static_cast<float>(area.left), static_cast<float>(area.top),
                       static_cast<float>(area.right), static_cast<float>(area.bottom));
}

// 補足（右寄せ）の文字組み（#2267）。入り切らなければ後ろを文字単位の「…」で切り、頭を残す（右
// 寄せの字組みを左の縁で切って字の欠片を出さない）。欄の幅が「…」に満たなければ作らない（描か
// ない）。
[[nodiscard]] bool trailing_trimmed(IDWriteFactory &dwrite, IDWriteTextFormat &format,
                                    IDWriteTextLayout &layout, const core::LayoutRect &area)
{
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    DWRITE_INLINE_OBJECT_METRICS metrics{};
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    return SUCCEEDED(layout.SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING)) &&
           SUCCEEDED(layout.SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) &&
           SUCCEEDED(dwrite.CreateEllipsisTrimmingSign(&format, sign.GetAddressOf())) &&
           SUCCEEDED(layout.SetTrimming(&trimming, sign.Get())) &&
           SUCCEEDED(sign->GetMetrics(&metrics)) &&
           metrics.width <= static_cast<float>(core::width_of(area));
}

// 名前の中のバイト位置 → UTF-16 の位置（DirectWrite の範囲）。読めない名前は値なし。
[[nodiscard]] std::optional<UINT32> utf16_at(std::string_view text, core::Offset at)
{
    const auto length = core::utf16_length(text.substr(0, std::min(at.value, text.size())));
    return length.has_value() ? std::optional{static_cast<UINT32>(length.value())} : std::nullopt;
}

[[nodiscard]] std::optional<DWRITE_TEXT_RANGE> utf16_range(std::string_view text,
                                                           const core::OffsetRange &range)
{
    const auto begin = utf16_at(text, range.begin);
    const auto end = utf16_at(text, range.end);
    return begin.has_value() && end.has_value() && end.value() > begin.value()
               ? std::optional{DWRITE_TEXT_RANGE{begin.value(), end.value() - begin.value()}}
               : std::nullopt;
}

template <typename Value> void append_bytes(std::string &out, Value value)
{
    const auto bytes = std::bit_cast<std::array<char, sizeof(Value)>>(value);
    out.append(bytes.data(), bytes.size());
}

// 2 つ目の保持（marks）の鍵の文字列の頭の印。当たった字に色を置いた名前・署名・説明の文・確定で
// 一緒に足す 1 行。
constexpr char marked_tag = 'm';
constexpr char signature_tag = 's';
constexpr char documentation_tag = 'd';
constexpr char addition_tag = 'a';
// 確定で一緒に足す 1 行の字の大きさ（DIP・操作の案内の補足と同じ 11.5）。
constexpr float addition_dips = 11.5F;
// 行内コードの地の角丸と、字の左右へ広げる幅（DIP）。
constexpr float code_radius_dips = 3.0F;
constexpr float code_inset_dips = 2.0F;
// 行内コードの地を引く範囲の数の上限（長い説明で 1 frame の hit test を増やさない）。
constexpr std::size_t code_shade_limit = 64;
// 行の外接の矩形の数（1 つの範囲が折り返しで分かれる数の上限）。
constexpr std::size_t code_boxes = 8;

// 折り返した文字組みの、高さ budget に入る行の高さの和（物理画素・切り上げ）と、入らない行が
// 残ったか。
[[nodiscard]] std::pair<std::int32_t, bool> visible(IDWriteTextLayout &layout, std::int32_t budget)
{
    UINT32 count = 0;
    std::ignore = layout.GetLineMetrics(nullptr, 0, &count);
    std::vector<DWRITE_LINE_METRICS> lines(count);
    if (count == 0 || FAILED(layout.GetLineMetrics(lines.data(), count, &count)))
    {
        return {0, false};
    }
    float sum = 0.0F;
    for (const DWRITE_LINE_METRICS &line : lines)
    {
        if (sum + line.height > static_cast<float>(budget) + 0.5F)
        {
            return {static_cast<std::int32_t>(std::ceil(sum)), true};
        }
        sum += line.height;
    }
    return {static_cast<std::int32_t>(std::ceil(sum)), false};
}

[[nodiscard]] std::int32_t shown_height(const PaletteRowLayouts::TextLayout &layout,
                                        std::int32_t budget)
{
    return layout == nullptr || budget <= 0 ? 0 : visible(*layout.Get(), budget).first;
}

// when が偽なら 0。
[[nodiscard]] constexpr std::int32_t only(bool when, std::int32_t value) noexcept
{
    return when ? value : 0;
}

// 書式の字体の名前（行内コードを鍵の書式と同じ等幅にする）。
[[nodiscard]] std::wstring family_of(IDWriteTextFormat &format)
{
    std::wstring name(format.GetFontFamilyNameLength() + 1U, L'\0');
    if (FAILED(format.GetFontFamilyName(name.data(), static_cast<UINT32>(name.size()))))
    {
        return {};
    }
    name.resize(name.size() - 1U);
    return name;
}

// 折り返す塊の文字組みの焼き方（上に寄せて左から・折り返す）。
[[nodiscard]] bool wrapping(IDWriteTextLayout &layout)
{
    return SUCCEEDED(layout.SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP)) &&
           SUCCEEDED(layout.SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR)) &&
           SUCCEEDED(layout.SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING));
}

// 文字の後ろを「…」で切る印を置く。
[[nodiscard]] bool ellipsis(IDWriteFactory &dwrite, IDWriteTextFormat &format,
                            IDWriteTextLayout &layout)
{
    Microsoft::WRL::ComPtr<IDWriteInlineObject> sign;
    const DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    return SUCCEEDED(dwrite.CreateEllipsisTrimmingSign(&format, sign.GetAddressOf())) &&
           SUCCEEDED(layout.SetTrimming(&trimming, sign.Get()));
}

// 署名の構文の色の区間に本文の構文の色の brush を置く。
void inked(IDWriteTextLayout &layout, const core::CompletionNoteText &note,
           const PreviewBrushes &brushes)
{
    for (const core::PreviewCodeColor &color : note.signature_colors)
    {
        const auto range = utf16_range(note.signature, core::OffsetRange{color.begin, color.end});
        auto *ink = brushes.of(preview_syntax_ink(color.role));
        if (range.has_value() && ink != nullptr)
        {
            std::ignore = layout.SetDrawingEffect(ink, range.value());
        }
    }
}

// 説明の文の行内コードと囲みのコードを等幅の字体 mono にする。
void monospaced(IDWriteTextLayout &layout, const core::CompletionNoteText &note,
                const std::wstring &mono)
{
    if (mono.empty())
    {
        return;
    }
    for (const core::OffsetRange &code : note.code)
    {
        const auto range = utf16_range(note.documentation, code);
        if (range.has_value())
        {
            std::ignore = layout.SetFontFamilyName(mono.c_str(), range.value());
        }
    }
}
} // namespace

CompletionPainter::CompletionPainter(ID2D1RenderTarget &target, ID2D1SolidColorBrush &brush,
                                     const ContextMenuText &text,
                                     CompletionLayouts &layouts) noexcept
    : target_(target), brush_(brush), text_(text), layouts_(layouts)
{
}

float CompletionPainter::scaled(float dips) const noexcept
{
    return dips * static_cast<float>(text_.dpi) / static_cast<float>(core::reference_dpi);
}

std::int32_t CompletionPainter::kind_width()
{
    auto &kept = layouts_.kind_width();
    if (kept.has_value())
    {
        return kept.value();
    }
    constexpr float unbounded = 4096.0F;
    float widest = 0.0F;
    for (const core::CompletionKind kind : core::completion_kinds)
    {
        const std::wstring word =
            core::to_utf16(core::completion_kind_word(kind)).value_or(std::wstring{});
        PaletteRowLayouts::TextLayout layout;
        DWRITE_TEXT_METRICS metrics{};
        if (text_.dwrite != nullptr && text_.key != nullptr &&
            SUCCEEDED(text_.dwrite->CreateTextLayout(word.c_str(), static_cast<UINT32>(word.size()),
                                                     text_.key, unbounded, unbounded,
                                                     layout.GetAddressOf())) &&
            SUCCEEDED(layout->GetMetrics(&metrics)))
        {
            widest = std::max(widest, metrics.widthIncludingTrailingWhitespace);
        }
    }
    kept = static_cast<std::int32_t>(std::ceil(widest));
    return kept.value();
}

void CompletionPainter::fill_panel(const core::LayoutRect &area, const core::Palette &palette)
{
    const auto panel =
        D2D1::RoundedRect(to_rect(area), scaled(panel_radius_dips), scaled(panel_radius_dips));
    brush_.SetColor(to_color(palette.panel));
    target_.FillRoundedRectangle(panel, &brush_);
    brush_.SetColor(to_color(palette.panel_border));
    target_.DrawRoundedRectangle(panel, &brush_, scaled(1.0F));
}

void CompletionPainter::paint(const application::CompletionView &view,
                              const core::CompletionFaceLayout &layout,
                              const core::Palette &palette, const core::SyntaxPalette &body)
{
    fill_panel(layout.panel, palette);
    const auto inset = core::to_pixels(row_inset_dips, text_.dpi);
    const std::size_t count = std::min(layout.rows, view.rows.size() - layout.first);
    for (std::size_t index = 0; index < count; ++index)
    {
        const std::size_t shown = layout.first + index;
        if (view.selected == shown)
        {
            const auto row = core::completion_face_row(layout, index);
            const core::LayoutRect chosen{row.left + inset, row.top, row.right - inset, row.bottom};
            brush_.SetColor(to_color(palette.current_line));
            target_.FillRoundedRectangle(D2D1::RoundedRect(to_rect(chosen), scaled(row_radius_dips),
                                                           scaled(row_radius_dips)),
                                         &brush_);
            frame(chosen, palette.text);
        }
        paint_row(view.rows.at(shown), layout, index, Colors{palette, body});
    }
}

void CompletionPainter::frame(const core::LayoutRect &area, core::RgbColor color)
{
    const float half = scaled(1.0F) / 2.0F;
    auto box = to_rect(area);
    box.left += half;
    box.top += half;
    box.right -= half;
    box.bottom -= half;
    brush_.SetColor(to_color(color));
    target_.DrawRoundedRectangle(
        D2D1::RoundedRect(box, scaled(row_radius_dips), scaled(row_radius_dips)), &brush_,
        scaled(1.0F));
}

void CompletionPainter::paint_row(const application::CompletionRowView &row,
                                  const core::CompletionFaceLayout &layout, std::size_t index,
                                  Colors colors)
{
    const core::Palette &palette = colors.first;
    const core::SyntaxPalette &body = colors.second;
    write(core::completion_kind_word(row.kind), TextStyle{text_.key, PaletteTextRole::plain},
          core::completion_face_mark(layout, index), core::completion_kind_color(body, row.kind));
    write_label(row, core::completion_face_label(layout, index), palette);
    if (layout.detailed && !row.detail.empty())
    {
        write(row.detail, TextStyle{text_.key, PaletteTextRole::trailing},
              core::completion_face_detail(layout, index), palette.muted);
    }
}

// 名前。当たった字があれば、その範囲に accent の brush を置いた文字組み（保持の鍵に brush の世代と
// 範囲を畳む）を text の色で 1 回だけ描く（字を描き重ねない・太さは変えない）。
void CompletionPainter::write_label(const application::CompletionRowView &row,
                                    const core::LayoutRect &area, const core::Palette &palette)
{
    if (row.hits.empty() || layouts_.brushes().of(PreviewInk::accent) == nullptr)
    {
        write(row.label, TextStyle{text_.name, PaletteTextRole::plain}, area, palette.text);
        return;
    }
    marked_key_.assign(1, marked_tag);
    append_bytes(marked_key_, layouts_.brushes().generation());
    append_bytes(marked_key_, row.label.size());
    marked_key_.append(row.label);
    for (const core::OffsetRange &hit : row.hits)
    {
        append_bytes(marked_key_, hit.begin.value);
        append_bytes(marked_key_, hit.end.value);
    }
    const auto layout = layouts_.marks().obtain(
        PaletteRowKey{text_.name, PaletteTextRole::plain, marked_key_, area, text_.dpi},
        [&] { return marked(row, area); });
    if (layout != nullptr)
    {
        draw(*layout.Get(), area, palette.text);
    }
}

// 説明の欄の 3 つの塊（署名・追加の 1 行・説明の文）。同じ字の列・同じ大きさ・同じ brush の世代
// なら覚えた文字組みと見える行の高さを使い、frame ごとに鍵を作らず行を測り直さない。
const CompletionLayouts::NoteBlocks &
CompletionPainter::note_blocks(const std::shared_ptr<const core::CompletionNoteText> &note,
                               const core::LayoutRect &box)
{
    auto &kept = layouts_.note();
    const auto generation = layouts_.brushes().generation();
    if (kept.has_value() && std::get<0>(kept.value()) == note && std::get<1>(kept.value()) == box &&
        std::get<2>(kept.value()) == generation)
    {
        return std::get<3>(kept.value());
    }
    const auto width = core::width_of(box);
    const auto gap = core::to_pixels(core::completion_note_rule_gap_dips, text_.dpi);
    const auto rule = (gap * 2) + core::to_pixels(1, text_.dpi);
    Shown sig = signature(*note, box);
    const auto room = core::height_of(box) - sig.second - only(sig.second > 0, rule);
    Shown add = addition(*note, core::LayoutRect{0, 0, width, room});
    const auto left = room - add.second - only(add.second > 0, gap);
    Shown doc = documentation(*note, core::LayoutRect{0, 0, width, left});
    kept = CompletionLayouts::NoteMemo{
        note, box, generation,
        CompletionLayouts::NoteBlocks{std::move(sig), std::move(add), std::move(doc)}};
    return std::get<3>(kept.value());
}

core::LayoutRect
CompletionPainter::paint_note(const std::shared_ptr<const core::CompletionNoteText> &note,
                              const core::CompletionNoteLayout &layout,
                              const core::Palette &palette)
{
    const auto widest = core::completion_note_inner(layout.area, text_.dpi);
    const auto &[sig, add, doc] =
        note_blocks(note, core::LayoutRect{0, 0, core::width_of(widest), core::height_of(widest)});
    const auto gap = core::to_pixels(core::completion_note_rule_gap_dips, text_.dpi);
    const auto rule = (gap * 2) + core::to_pixels(1, text_.dpi);
    const auto between = only(doc.second > 0 && add.second > 0, gap);
    const auto body = doc.second + between + add.second;
    // 本文（説明の文か追加の 1 行）が 1 行も入らなければ区切りを引かない。
    const auto split = only(sig.second > 0 && body > 0, rule);
    const auto panel = core::completion_note_panel(layout, sig.second + split + body);
    fill_panel(panel, palette);
    const auto inner = core::completion_note_inner(panel, text_.dpi);
    target_.PushAxisAlignedClip(to_rect(inner), D2D1_ANTIALIAS_MODE_ALIASED);
    auto top = inner.top + place(sig, inner, inner.top, palette.text);
    if (split != 0)
    {
        const auto line = top + gap;
        brush_.SetColor(to_color(palette.panel_border));
        target_.FillRectangle(to_rect(core::LayoutRect{inner.left, line, inner.right,
                                                       line + core::to_pixels(1, text_.dpi)}),
                              &brush_);
        top += split;
    }
    if (doc.second > 0)
    {
        shade_code(*note, *doc.first.Get(),
                   core::LayoutRect{inner.left, top, inner.right, top + doc.second}, palette);
        top += place(doc, inner, top, palette.text) + between;
    }
    std::ignore = place(add, inner, top, palette.muted);
    target_.PopAxisAlignedClip();
    return panel;
}

std::int32_t CompletionPainter::place(const Shown &shown, const core::LayoutRect &inner,
                                      std::int32_t top, core::RgbColor color)
{
    if (shown.first == nullptr || shown.second <= 0)
    {
        return 0;
    }
    draw(*shown.first.Get(), core::LayoutRect{inner.left, top, inner.right, top + shown.second},
         color);
    return shown.second;
}

// 署名（等幅の鍵の書式で折り返す）。構文の色の区間に本文の構文の色の brush を置く。
CompletionPainter::Shown CompletionPainter::signature(const core::CompletionNoteText &note,
                                                      const core::LayoutRect &box)
{
    if (note.signature.empty() || text_.key == nullptr)
    {
        return {};
    }
    marked_key_.assign(1, signature_tag);
    append_bytes(marked_key_, layouts_.brushes().generation());
    marked_key_.append(note.signature);
    const auto layout = layouts_.marks().obtain(
        PaletteRowKey{text_.key, PaletteTextRole::plain, marked_key_, box, text_.dpi},
        [&]() -> PaletteRowLayouts::TextLayout
        {
            auto made_layout =
                made(note.signature, TextStyle{text_.key, PaletteTextRole::plain}, box);
            if (made_layout == nullptr || !wrapping(*made_layout.Get()))
            {
                return nullptr;
            }
            inked(*made_layout.Get(), note, layouts_.brushes());
            return fitted(made_layout, *text_.key, box);
        });
    return Shown{layout, shown_height(layout, core::height_of(box))};
}

// 説明の文（UI の字体 13 DIP・行の高さ 20 DIP で折り返す）。行内コードは鍵の書式の等幅の字体。
CompletionPainter::Shown CompletionPainter::documentation(const core::CompletionNoteText &note,
                                                          const core::LayoutRect &box)
{
    IDWriteTextFormat *prose =
        text_.dwrite != nullptr ? layouts_.prose(*text_.dwrite, text_.dpi) : nullptr;
    if (note.documentation.empty() || prose == nullptr || text_.key == nullptr)
    {
        return {};
    }
    marked_key_.assign(1, documentation_tag);
    for (const core::OffsetRange &code : note.code)
    {
        append_bytes(marked_key_, code.begin.value);
        append_bytes(marked_key_, code.end.value);
    }
    append_bytes(marked_key_, note.code.size());
    marked_key_.append(note.documentation);
    const auto layout = layouts_.marks().obtain(
        PaletteRowKey{prose, PaletteTextRole::plain, marked_key_, box, text_.dpi},
        [&]() -> PaletteRowLayouts::TextLayout
        {
            auto made_layout =
                made(note.documentation, TextStyle{prose, PaletteTextRole::plain}, box);
            if (made_layout == nullptr || !wrapping(*made_layout.Get()))
            {
                return nullptr;
            }
            monospaced(*made_layout.Get(), note, family_of(*text_.key));
            return fitted(made_layout, *prose, box);
        });
    return Shown{layout, shown_height(layout, core::height_of(box))};
}

// 確定で一緒に足す 1 行（説明の文の書式を 11.5 DIP にして折り返さず、入り切らなければ「…」）。
CompletionPainter::Shown CompletionPainter::addition(const core::CompletionNoteText &note,
                                                     const core::LayoutRect &box)
{
    IDWriteTextFormat *prose =
        text_.dwrite != nullptr ? layouts_.prose(*text_.dwrite, text_.dpi) : nullptr;
    if (note.addition.empty() || prose == nullptr)
    {
        return {};
    }
    marked_key_.assign(1, addition_tag);
    marked_key_.append(note.addition);
    const auto layout = layouts_.marks().obtain(
        PaletteRowKey{prose, PaletteTextRole::plain, marked_key_, box, text_.dpi},
        [&]() -> PaletteRowLayouts::TextLayout
        {
            auto made_layout = made(note.addition, TextStyle{prose, PaletteTextRole::plain}, box);
            const auto length = core::utf16_length(note.addition).value_or(0);
            return made_layout != nullptr &&
                           SUCCEEDED(made_layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP)) &&
                           SUCCEEDED(made_layout->SetFontSize(
                               scaled(addition_dips),
                               DWRITE_TEXT_RANGE{0, static_cast<UINT32>(length)})) &&
                           ellipsis(*text_.dwrite, *prose, *made_layout.Get())
                       ? made_layout
                       : nullptr;
        });
    return Shown{layout, shown_height(layout, core::height_of(box))};
}

// 行内コードの地（本文の地 background の角丸・面より暗い側・字の左右へ 2 DIP
// 広げる）。見える行の外の箱は引かない。
void CompletionPainter::shade_code(const core::CompletionNoteText &note, IDWriteTextLayout &layout,
                                   const core::LayoutRect &area, const core::Palette &palette)
{
    brush_.SetColor(to_color(palette.background));
    const float inset = scaled(code_inset_dips);
    for (std::size_t index = 0; index < std::min(note.code.size(), code_shade_limit); ++index)
    {
        const auto range = utf16_range(note.documentation, note.code.at(index));
        std::array<DWRITE_HIT_TEST_METRICS, code_boxes> boxes{};
        UINT32 count = 0;
        if (!range.has_value() || FAILED(layout.HitTestTextRange(
                                      range.value().startPosition, range.value().length,
                                      static_cast<float>(area.left), static_cast<float>(area.top),
                                      boxes.data(), static_cast<UINT32>(boxes.size()), &count)))
        {
            continue;
        }
        boxes_in(std::span{boxes}.first(std::min<std::size_t>(count, boxes.size())), area, inset);
    }
}

void CompletionPainter::boxes_in(std::span<const DWRITE_HIT_TEST_METRICS> boxes,
                                 const core::LayoutRect &area, float inset)
{
    for (const DWRITE_HIT_TEST_METRICS &box : boxes)
    {
        if (box.top + box.height <= static_cast<float>(area.bottom) + 0.5F)
        {
            target_.FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(box.left - inset, box.top,
                                              box.left + box.width + inset, box.top + box.height),
                                  scaled(code_radius_dips), scaled(code_radius_dips)),
                &brush_);
        }
    }
}

// 折り返した文字組みを box の高さで行の境目に切る。はみ出す行があれば、文字組みの高さを見える行
// までにして、最後の見える行の終わりを「…」にする（DirectWrite の省略は箱の高さで行を落とす）。
PaletteRowLayouts::TextLayout CompletionPainter::fitted(PaletteRowLayouts::TextLayout layout,
                                                        IDWriteTextFormat &format,
                                                        const core::LayoutRect &box) const
{
    const auto [height, overflow] = visible(*layout.Get(), core::height_of(box));
    if (!overflow)
    {
        return layout;
    }
    return height > 0 && text_.dwrite != nullptr &&
                   SUCCEEDED(layout->SetMaxHeight(static_cast<float>(height))) &&
                   ellipsis(*text_.dwrite, format, *layout.Get())
               ? layout
               : nullptr;
}

void CompletionPainter::write(std::string_view text, TextStyle style, const core::LayoutRect &area,
                              core::RgbColor color)
{
    const auto layout =
        layouts_.rows().obtain(PaletteRowKey{style.first, style.second, text, area, text_.dpi},
                               [&] { return made(text, style, area); });
    if (layout == nullptr)
    {
        return;
    }
    draw(*layout.Get(), area, color);
}

void CompletionPainter::draw(IDWriteTextLayout &layout, const core::LayoutRect &area,
                             core::RgbColor color)
{
    brush_.SetColor(to_color(color));
    target_.DrawTextLayout(
        D2D1::Point2F(static_cast<float>(area.left), static_cast<float>(area.top)), &layout,
        &brush_, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

// 当たった字の範囲に accent の brush を置いた名前の文字組み。読めない範囲は色を置かない。
PaletteRowLayouts::TextLayout CompletionPainter::marked(const application::CompletionRowView &row,
                                                        const core::LayoutRect &area) const
{
    auto layout = made(row.label, TextStyle{text_.name, PaletteTextRole::plain}, area);
    auto *accent = layouts_.brushes().of(PreviewInk::accent);
    if (layout == nullptr || accent == nullptr)
    {
        return layout;
    }
    for (const core::OffsetRange &hit : row.hits)
    {
        const auto range = utf16_range(row.label, hit);
        if (range.has_value() && FAILED(layout->SetDrawingEffect(accent, range.value())))
        {
            return nullptr;
        }
    }
    return layout;
}

PaletteRowLayouts::TextLayout CompletionPainter::made(std::string_view text, TextStyle style,
                                                      const core::LayoutRect &area) const
{
    const std::wstring wide = core::to_utf16(text).value_or(std::wstring{});
    PaletteRowLayouts::TextLayout layout;
    if (text_.dwrite == nullptr || style.first == nullptr ||
        FAILED(text_.dwrite->CreateTextLayout(wide.c_str(), static_cast<UINT32>(wide.size()),
                                              style.first, static_cast<float>(core::width_of(area)),
                                              static_cast<float>(core::height_of(area)),
                                              layout.GetAddressOf())))
    {
        return nullptr;
    }
    switch (style.second)
    {
    case PaletteTextRole::plain:
    case PaletteTextRole::trimmed:
    case PaletteTextRole::folded:
    case PaletteTextRole::words:
    case PaletteTextRole::characters:
        return layout;
    case PaletteTextRole::trailing:
        return trailing_trimmed(*text_.dwrite, *style.first, *layout.Get(), area) ? layout
                                                                                  : nullptr;
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
