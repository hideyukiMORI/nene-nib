#include "VisualTextView.hpp"

#include "ComposedLine.hpp"
#include "GiantLine.hpp"
#include "GiantLineWindow.hpp"
#include "GridPoint.hpp"
#include "ScrollBounds.hpp"
#include "Utf8.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimToplineUpdate.hpp"
#include "VimToplineWindow.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <array>
#include <limits>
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
[[nodiscard]] core::VisualPosition visual_first(const ScrollState &scroll) noexcept
{
    return core::VisualPosition{scroll.first_visible, scroll.first_row};
}

[[nodiscard]] std::size_t magnitude(std::int64_t amount) noexcept
{
    return amount < 0 ? static_cast<std::size_t>(-(amount + 1)) + 1
                      : static_cast<std::size_t>(amount);
}

// 巨大な行の窓では、本文の桁を窓の中の桁に写す（ADR 0139）。窓の外は窓の端に畳む。
[[nodiscard]] core::DisplayCaret shown_caret(const LineView &line, core::TextCaret caret,
                                             core::TextPosition composing)
{
    const auto source = caret.position.column.value > 0 ? caret.position.column.value - 1 : 0;
    auto column = core::Column{
        core::display_position(line.display, source - std::min(source, line.window.code_point)) +
        1};
    if (line.composed.has_value())
    {
        const auto &inserted = line.composed.value();
        if (caret.position == composing)
        {
            return core::DisplayCaret{inserted.cursor, core::CaretAffinity::leading};
        }
        if (column.value >= inserted.insertion_column.value)
        {
            column.value += inserted.inserted_columns;
        }
    }
    return core::DisplayCaret{column, caret.affinity};
}

// キャレットの行の窓の始まりの仮想桁（キャレットが巨大な行に無ければ 0・ADR 0139 の決定 5）。
[[nodiscard]] std::size_t origin_of(const EditorState &state, core::TextPosition caret)
{
    const auto &text = state.vim_text();
    const auto *index = giant_line_index(text, caret.line);
    if (index == nullptr)
    {
        return 0;
    }
    return giant_window_at(*index, text, caret.line, state.selection().caret).first.column;
}
// 段の答えが位置 at を含むか（ADR 0144 の決定 2・#664）。[start, end)、最後の段は行末も含む。
[[nodiscard]] bool holds(const core::VimRowSpan &span, core::Offset at) noexcept
{
    return span.start.value <= at.value &&
           (at.value < span.end.value || (span.row + 1 >= span.rows && at.value <= span.end.value));
}

// 段の区切りの UTF-8（DirectWrite は折り返さない書式でもここで段を分ける）。
constexpr std::string_view line_separator = "\xE2\x80\xA8";
constexpr std::string_view paragraph_separator = "\xE2\x80\xA9";

// 見えている行数に足す保持の余り（画面の上下に半分かかる行と、キャレットの行）。
constexpr std::size_t shown_margin = 4;
} // namespace

VisualTextView::VisualTextView(const EditorState &state, TextLayoutPort &layouts,
                               core::TextViewGeometry geometry,
                               const std::optional<core::EditorSettings> &previewed)
    : state_(state), layouts_(layouts), geometry_(geometry),
      layout_settings_(previewed.has_value() ? previewed.value() : state.settings()),
      caret_(state.vim_text().position_of(state.selection().caret)),
      advance_(window_advance(geometry))
{
    if (!gridded())
    {
        origin_ = origin_of(state_, caret_);
        return;
    }
    // 1 升の幅は ui の事実なので port から読む（ADR 0140・試作の D）。升の数は窓の幅に入る数。
    const auto cell =
        layouts_.cell(TextLayoutRequest{{}, layout_settings_, geometry_, core::DisplayForm::grid});
    if (!cell)
    {
        grid_failure_ = cell.error();
        return;
    }
    cell_width_ = cell.value().width;
    grid_columns_ =
        static_cast<std::size_t>(std::max(static_cast<float>(geometry_.width) / cell_width_, 1.0F));
}

LineView VisualTextView::line(core::LineNumber number) const
{
    return line_at(number, std::nullopt);
}

LineView VisualTextView::line_at(core::LineNumber number, std::optional<core::Offset> anchor) const
{
    number.value = std::clamp<std::size_t>(number.value, 1, state_.vim_text().line_count());
    if (const auto *index = giant_line_index(state_.vim_text(), number); index != nullptr)
    {
        return giant_line(number, *index, anchor);
    }
    auto text = state_.vim_text().line_text(number);
    auto display = core::display_line(text);
    LineView result{number, std::move(text), std::move(display), core::no_selection_span(),
                    {},     std::nullopt};
    result.tab_stop = state_.text().tab_stop();
    compose(result);
    result.left = offset_of(result) - state_.scroll().horizontal;
    return result;
}

// 窓の中の本文だけを text_range で読む（決定 3）。錨はキャレットか、横の送りの左端の仮想桁。
LineView VisualTextView::giant_line(core::LineNumber number, const core::VirtualColumnIndex &index,
                                    std::optional<core::Offset> anchor) const
{
    const auto &text = state_.vim_text();
    if (!anchor.has_value())
    {
        const auto left =
            static_cast<std::size_t>(std::max(state_.scroll().horizontal, 0.0F) / advance_);
        anchor = number == caret_.line ? state_.selection().caret
                                       : index.byte_at_virtual_column(text, number, origin_ + left);
    }
    auto [window, range] = giant_window_at(index, text, number, anchor.value());
    window.x = window_x(window.column, origin_, advance_);
    auto shown = text.text_range(range.begin, range.end);
    auto display = core::display_line(shown);
    LineView result{number, std::move(shown), std::move(display), core::no_selection_span(),
                    {},     std::nullopt};
    result.window = window;
    result.tab_stop = state_.text().tab_stop();
    compose(result);
    result.left = offset_of(result) - state_.scroll().horizontal;
    return result;
}

void VisualTextView::compose(LineView &result) const
{
    const auto &composition = state_.composition();
    if (result.number != caret_.line || !composition.has_value() ||
        state_.command_input().has_value())
    {
        return;
    }
    const auto shift = std::min(result.window.code_point, caret_.column.value - 1);
    result.composed = composed_line(result.display, core::Column{caret_.column.value - shift},
                                    composition.value());
}

// 折り返す設定の普通の行は送らない（原点は欄の左端・x は送りを足した値）。巨大な行は窓の x、
// 折り返さない設定の普通の行は行頭（origin の窓から見た行頭の x）。
float VisualTextView::offset_of(const LineView &line) const noexcept
{
    if (line.window.active)
    {
        return line.window.x;
    }
    if (state_.settings().wrapping == core::LineWrapping::wrap || geometry_.width <= 0)
    {
        return state_.scroll().horizontal;
    }
    return -static_cast<float>(origin_) * advance_;
}

bool VisualTextView::gridded() const noexcept
{
    return state_.display() == core::DisplayForm::grid && geometry_.width > 0;
}

std::expected<GridCells, TextLayoutFailure> VisualTextView::grid_cells() const
{
    if (grid_columns_ == 0)
    {
        return std::unexpected(grid_failure_.value_or(TextLayoutFailure::unavailable));
    }
    const auto index = state_.vim_text().virtual_columns();
    if (!index)
    {
        return std::unexpected(TextLayoutFailure::unavailable);
    }
    return GridCells{index.value().get(), state_.vim_text(), grid_columns_};
}

std::expected<std::size_t, TextLayoutFailure>
VisualTextView::grid_rows(core::LineNumber number) const
{
    auto cells = grid_cells();
    if (!cells)
    {
        return std::unexpected(cells.error());
    }
    number.value = std::clamp<std::size_t>(number.value, 1, state_.vim_text().line_count());
    return cells.value().rows(number);
}

// 行頭に立つ trailing のキャレットは前の画面行の右端に描く（文字組みの hit と同じ見え方）。
core::GridPoint VisualTextView::grid_point(GridCells &cells, core::TextCaret caret) const
{
    auto point = cells.point_of(caret.position.line, state_.vim_text().offset_of(caret.position));
    if (caret.affinity == core::CaretAffinity::trailing && point.cell == 0 && point.row > 0)
    {
        point = core::GridPoint{point.row - 1, grid_columns_};
    }
    return point;
}

std::expected<core::GridPoint, TextLayoutFailure>
VisualTextView::grid_point(core::TextCaret caret) const
{
    auto cells = grid_cells();
    if (!cells)
    {
        return std::unexpected(cells.error());
    }
    return grid_point(cells.value(), caret);
}

std::expected<core::TextLocation, TextLayoutFailure>
VisualTextView::grid_location(core::TextCaret caret) const
{
    const auto point = grid_point(caret);
    if (!point)
    {
        return std::unexpected(point.error());
    }
    return core::TextLocation{point.value().row,
                              static_cast<float>(point.value().cell) * cell_width_};
}

// x は最も近い升の境目へ丸める。右端（columns）を指したら、そこに立つ文字の前に trailing で置く。
std::expected<core::TextCaret, TextLayoutFailure>
VisualTextView::grid_caret_at(core::VisualPosition at, float x) const
{
    auto cells = grid_cells();
    if (!cells)
    {
        return std::unexpected(cells.error());
    }
    const auto &text = state_.vim_text();
    const core::LineNumber number{std::clamp<std::size_t>(at.line.value, 1, text.line_count())};
    const auto rows = cells.value().rows(number);
    const auto nearest = std::clamp((std::max(x, 0.0F) / cell_width_) + 0.5F, 0.0F,
                                    static_cast<float>(grid_columns_));
    const core::GridPoint point{std::min(at.row, rows - 1), static_cast<std::size_t>(nearest)};
    const auto offset = cells.value().byte_of(number, point);
    const auto affinity = point.cell == grid_columns_ && offset != text.line_end(number)
                              ? core::CaretAffinity::trailing
                              : core::CaretAffinity::leading;
    return core::TextCaret{text.position_of(offset), affinity};
}

VisualTextView::SharedLine VisualTextView::shown(core::LineNumber number)
{
    number.value = std::clamp<std::size_t>(number.value, 1, state_.vim_text().line_count());
    const auto found = std::ranges::find_if(shown_, [number](const SharedLine &value)
                                            { return value->number == number; });
    if (found != shown_.end())
    {
        return *found;
    }
    // 歩きが上限を超えて戻ってきたら作り直す（正しさは変わらない）。
    const auto limit = std::max<std::size_t>(state_.scroll().visible_lines, 1) + shown_margin;
    if (shown_.size() >= limit)
    {
        shown_.erase(shown_.begin());
    }
    shown_.push_back(std::make_shared<const LineView>(line(number)));
    return shown_.back();
}

TextLayoutRequest VisualTextView::request(const LineView &line) const
{
    return TextLayoutRequest{
        presented_text(line), layout_settings_, geometry_,    core::DisplayForm::text, {},
        line.window,          line.number,      line.tab_stop};
}

// 巨大な行は折り返さないので 1 画面行（ADR 0139 の決定 2）。行の全体を読まない。
std::expected<std::size_t, TextLayoutFailure> VisualTextView::rows(core::LineNumber number)
{
    if (geometry_.width <= 0)
    {
        return 1;
    }
    if (gridded())
    {
        return grid_rows(number);
    }
    number.value = std::clamp<std::size_t>(number.value, 1, state_.vim_text().line_count());
    if (giant_line_index(state_.vim_text(), number) != nullptr || unbroken(number))
    {
        return 1;
    }
    const auto made = shown(number);
    return layouts_.rows(request(*made));
}

// 折り返さない設定の行は、表示文字列に段の区切り（U+2028 / U+2029・表示でも素のまま残る）が
// 無ければ 1 画面行。行の全体の表示文字列を作らずに答える（#1899）。IME の差し込みのある行と
// 区切りのある行は今までどおり layout に問う。
bool VisualTextView::unbroken(core::LineNumber number) const
{
    if (state_.settings().wrapping != core::LineWrapping::no_wrap ||
        (number == caret_.line && state_.composition().has_value()))
    {
        return false;
    }
    const auto text = state_.vim_text().line_text(number);
    // 区切りの先頭のバイトだけを 1 バイトの探索で拾い、続く 3 バイトを比べる。
    for (auto at = text.find(line_separator.front()); at != std::string::npos;
         at = text.find(line_separator.front(), at + 1))
    {
        const auto here = std::string_view(text).substr(at, line_separator.size());
        if (here == line_separator || here == paragraph_separator)
        {
            return false;
        }
    }
    return true;
}

std::expected<core::TextLocation, TextLayoutFailure> VisualTextView::location(core::TextCaret caret)
{
    if (geometry_.width <= 0)
    {
        return core::TextLocation{0, static_cast<float>(caret.position.column.value - 1)};
    }
    if (gridded())
    {
        return grid_location(caret);
    }
    // 巨大な行は位置そのものを錨にした窓で求める（incsearch の preview も窓の中に来る）。
    const auto &text = state_.vim_text();
    const auto *index = giant_line_index(text, caret.position.line);
    // 巨大な行の窓は位置ごとに錨が違うので保持を通さない（#529 の保持は既定の錨の行だけ）。
    const auto made =
        index == nullptr ? shown(caret.position.line)
                         : std::make_shared<const LineView>(line_at(
                               caret.position.line, giant_offset_of(*index, text, caret.position)));
    const auto &shown_line = *made;
    auto located = layouts_.locate(request(shown_line), shown_caret(shown_line, caret, caret_));
    if (located)
    {
        located.value().x += offset_of(shown_line);
    }
    return located;
}

std::expected<core::VisualPosition, TextLayoutFailure>
VisualTextView::position(core::TextCaret caret)
{
    const auto located = location(caret);
    if (!located)
    {
        return std::unexpected(located.error());
    }
    return core::VisualPosition{caret.position.line, located.value().row};
}

std::expected<core::TextCaret, TextLayoutFailure> VisualTextView::caret_at(core::VisualPosition at,
                                                                           float x)
{
    if (geometry_.width <= 0)
    {
        const core::TextPosition desired{
            at.line, core::Column{static_cast<std::size_t>(std::max(x, 0.0F)) + 1}};
        return core::TextCaret{state_.vim_text().position_of(state_.vim_text().offset_of(desired))};
    }
    if (gridded())
    {
        return grid_caret_at(at, x);
    }
    const auto made = shown(at.line);
    const auto &shown_line = *made;
    const auto local = x - offset_of(shown_line);
    if (const auto outside = outside_window(shown_line, local); outside.has_value())
    {
        return outside.value();
    }
    const auto hit = layouts_.hit(request(shown_line), core::TextLocation{at.row, local});
    if (!hit)
    {
        return std::unexpected(hit.error());
    }
    return core::TextCaret{source_position(shown_line, hit.value().column), hit.value().affinity};
}

core::TextPosition VisualTextView::source_position(const LineView &line, core::Column column) const
{
    const auto shown =
        line.composed.has_value() ? uncomposed_column(line.composed.value(), column) : column;
    return core::TextPosition{line.number,
                              core::Column{core::source_column(line.display, shown.value - 1) + 1 +
                                           line.window.code_point}};
}

// 見積もった仮想桁が窓の両端の外なら、索引の逆引きで本文の位置にする（ADR 0139 の決定 4）。
// End の x は float の最大、Home の x は最小なので、それぞれ行末と行頭に着く。
std::optional<core::TextCaret> VisualTextView::outside_window(const LineView &line,
                                                              float local) const
{
    if (!line.window.active)
    {
        return std::nullopt;
    }
    const auto estimate = static_cast<double>(line.window.column) +
                          (static_cast<double>(local) / static_cast<double>(advance_));
    if (local >= 0.0F && estimate < static_cast<double>(line.window.end_column))
    {
        return std::nullopt;
    }
    const auto &text = state_.vim_text();
    const auto *index = giant_line_index(text, line.number);
    if (index == nullptr)
    {
        return std::nullopt;
    }
    // 上限は行末の仮想桁。1 バイトが占める桁は Tab の幅（最大 9999）しだいなので、バイト数からは
    // 見積もらない（ADR 0140 の 2026-12-24 の追補・索引の塊 1 つを読むだけ）。
    const auto limit =
        static_cast<double>(index->virtual_column_at(text, text.line_end(line.number)));
    const auto column = static_cast<std::size_t>(std::clamp(estimate, 0.0, limit));
    const auto offset = index->byte_at_virtual_column(text, line.number, column);
    return core::TextCaret{giant_position_of(*index, text, line.number, offset)};
}

std::expected<core::VimRowSpan, TextLayoutFailure>
VisualTextView::row_span(const core::VimRowRequest &request)
{
    const auto &text = state_.vim_text();
    const core::LineNumber number{
        std::clamp<std::size_t>(request.line.value, 1, text.line_count())};
    const auto *const at = std::get_if<core::Offset>(&request.target);
    auto found = row_bounds(number, request.target);
    if (found && at != nullptr)
    {
        found = containing(number, found.value(), *at);
    }
    if (!found)
    {
        return std::unexpected(found.error());
    }
    // 画面行の始まりと終わりと問いの位置の仮想桁は索引から引く（O(塊)・ADR 0144 の決定 3 の追補・
    // ADR 0145 の決定 3）。行を写さない。
    auto span = found.value();
    span.start_column = core::virtual_column(text, span.start).value - 1;
    const auto end_column = core::virtual_column(text, span.end).value - 1;
    span.width = end_column - std::min(end_column, span.start_column);
    span.column = at != nullptr ? core::virtual_column(text, *at).value - 1 : span.start_column;
    return span;
}

std::expected<core::VimRowSpan, TextLayoutFailure>
VisualTextView::row_bounds(core::LineNumber number,
                           const std::variant<core::Offset, std::size_t> &target)
{
    if (gridded())
    {
        return grid_row_bounds(number, target);
    }
    const auto &text = state_.vim_text();
    if (geometry_.width <= 0 || giant_line_index(text, number) != nullptr)
    {
        return core::VimRowSpan{number, 0, text.line_start(number), text.line_end(number), 1, 0};
    }
    return text_row_bounds(number, target);
}

std::expected<core::VimRowSpan, TextLayoutFailure>
VisualTextView::grid_row_bounds(core::LineNumber number,
                                const std::variant<core::Offset, std::size_t> &target) const
{
    auto cells = grid_cells();
    if (!cells)
    {
        return std::unexpected(cells.error());
    }
    const auto &text = state_.vim_text();
    const auto count = cells.value().rows(number);
    const auto *const at = std::get_if<core::Offset>(&target);
    const auto row = std::min(at != nullptr ? cells.value().point_of(number, *at).row
                                            : std::get<std::size_t>(target),
                              count - 1);
    const auto start =
        row == 0 ? text.line_start(number) : cells.value().byte_of(number, core::GridPoint{row, 0});
    const auto end = row + 1 < count ? cells.value().byte_of(number, core::GridPoint{row + 1, 0})
                                     : text.line_end(number);
    return core::VimRowSpan{number, row, start, end, count, 0};
}

// 段の番号と範囲を文字組みの row の 1 回の答え（同じ 1 つの layout の行の metrics）から作る
// （#664）。位置の問いは表示の桁の先頭側で問う。最初の段は行頭、最後の段は行末で閉じる。
std::expected<core::VimRowSpan, TextLayoutFailure>
VisualTextView::text_row_bounds(core::LineNumber number,
                                const std::variant<core::Offset, std::size_t> &target)
{
    const auto &text = state_.vim_text();
    const auto made = shown(number);
    const auto &shown_line = *made;
    std::variant<core::Column, std::size_t> asked{std::in_place_type<std::size_t>, 0};
    if (const auto *const at = std::get_if<core::Offset>(&target); at != nullptr)
    {
        asked = shown_caret(shown_line, core::TextCaret{text.position_of(*at)}, caret_).column;
    }
    else
    {
        asked = std::get<std::size_t>(target);
    }
    const auto answered = layouts_.row(request(shown_line), asked);
    if (!answered)
    {
        return std::unexpected(answered.error());
    }
    const auto &row = answered.value();
    const auto start = row.row == 0 ? text.line_start(number)
                                    : text.offset_of(source_position(shown_line, row.start));
    const auto end = row.row + 1 < row.rows ? text.offset_of(source_position(shown_line, row.end))
                                            : text.line_end(number);
    return core::VimRowSpan{number, row.row, start, end, std::max<std::size_t>(row.rows, 1), 0};
}

std::expected<core::VimRowSpan, TextLayoutFailure>
VisualTextView::containing(core::LineNumber number, const core::VimRowSpan &found, core::Offset at)
{
    if (holds(found, at))
    {
        return found;
    }
    // 前の段（段 0 には無い）と次の段（最後の段には無い）を 1 回ずつ引く。
    std::vector<std::size_t> beside;
    if (found.row > 0)
    {
        beside.push_back(found.row - 1);
    }
    if (found.row + 1 < found.rows)
    {
        beside.push_back(found.row + 1);
    }
    for (const auto row : beside)
    {
        const auto again = row_bounds(number, row);
        if (again && holds(again.value(), at))
        {
            return again.value();
        }
    }
    return std::unexpected(TextLayoutFailure::unavailable);
}

std::size_t VisualTextView::horizontal_columns() const
{
    if (!scrolls_horizontally(caret_.line))
    {
        return 0;
    }
    return window_columns();
}

std::size_t VisualTextView::row_columns() const
{
    if (gridded())
    {
        return grid_columns_;
    }
    if (state_.settings().wrapping != core::LineWrapping::wrap || geometry_.width <= 0 ||
        giant_line_index(state_.vim_text(), caret_.line) != nullptr)
    {
        return 0;
    }
    return window_columns();
}

std::size_t VisualTextView::window_columns() const
{
    return std::max<std::size_t>(
        static_cast<std::size_t>(static_cast<float>(geometry_.width) / advance_), 1);
}

// 升 column の x。巨大な行は origin からの見積もり（決定 9）、普通の行はその升を含む文字の x に、
// 文字の中の升の分だけ平均の字幅を足す（左端で半分欠けた全角の leftcol も同じ値に戻る）。
std::expected<float, TextLayoutFailure>
VisualTextView::horizontal_of_column(core::LineNumber number, std::size_t column)
{
    const auto &text = state_.vim_text();
    if (giant_line_index(text, number) != nullptr)
    {
        return window_x(column, origin_, advance_);
    }
    const auto offset =
        core::offset_at_virtual_column(text, number, core::VirtualColumn{column + 1});
    const auto start = core::virtual_column(text, offset).value - 1;
    const auto located = location(core::TextCaret{text.position_of(offset)});
    if (!located)
    {
        return std::unexpected(located.error());
    }
    return located.value().x + (static_cast<float>(column - std::min(column, start)) * advance_);
}

// horizontal_of_column の逆。x を叩いた文字が x より右から始まるなら前の文字へ戻し、その文字の升に
// 文字の中の升（平均の字幅で割って丸める）を足す。
std::expected<std::size_t, TextLayoutFailure>
VisualTextView::column_of_horizontal(core::LineNumber number, float horizontal)
{
    const auto &text = state_.vim_text();
    if (giant_line_index(text, number) != nullptr)
    {
        return origin_ + static_cast<std::size_t>((std::max(horizontal, 0.0F) / advance_) + 0.5F);
    }
    const auto hit = caret_at(core::VisualPosition{number, 0}, horizontal);
    if (!hit)
    {
        return std::unexpected(hit.error());
    }
    const auto line_start = text.line_start(number);
    auto offset = text.offset_of(hit.value().position);
    auto located = location(core::TextCaret{text.position_of(offset)});
    // 戻すときだけ行を 1 回写す（巨大な行はここへ来ない・戻す周ごとには写さない）。
    std::string content;
    while (located && located.value().x > horizontal && line_start < offset)
    {
        if (content.empty())
        {
            content = text.line_text(number);
        }
        offset = core::Offset{
            line_start.value +
            core::vim_character_start(content, core::Offset{offset.value - line_start.value})
                .value};
        located = location(core::TextCaret{text.position_of(offset)});
    }
    if (!located)
    {
        return std::unexpected(located.error());
    }
    const auto inside = std::max(horizontal - located.value().x, 0.0F) / advance_;
    return core::virtual_column(text, offset).value - 1 + static_cast<std::size_t>(inside + 0.5F);
}

std::expected<float, TextLayoutFailure> VisualTextView::followed_horizontal(core::TextCaret caret)
{
    if (!scrolls_horizontally(caret.position.line))
    {
        return 0.0F;
    }
    const auto located = location(caret);
    if (!located)
    {
        return std::unexpected(located.error());
    }
    return horizontal_for(caret, located.value().x);
}

bool VisualTextView::scrolls_horizontally(core::LineNumber number) const
{
    const bool giant = giant_line_index(state_.vim_text(), number) != nullptr;
    return !(state_.settings().wrapping == core::LineWrapping::wrap && !giant) &&
           geometry_.width > 0 && !gridded();
}

std::expected<core::VisualPosition, TextLayoutFailure> VisualTextView::last()
{
    const core::LineNumber number{state_.vim_text().line_count()};
    const auto count = rows(number);
    if (!count)
    {
        return std::unexpected(count.error());
    }
    return core::VisualPosition{number, count.value() - 1};
}

std::expected<ShiftedPosition, TextLayoutFailure> VisualTextView::forward(core::VisualPosition from,
                                                                          std::size_t amount)
{
    while (true)
    {
        const auto count = rows(from.line);
        if (!count)
        {
            return std::unexpected(count.error());
        }
        from.row = std::min(from.row, count.value() - 1);
        const auto available = count.value() - 1 - from.row;
        if (amount <= available)
        {
            return ShiftedPosition{core::VisualPosition{from.line, from.row + amount}, false};
        }
        if (from.line.value == state_.vim_text().line_count())
        {
            return ShiftedPosition{core::VisualPosition{from.line, count.value() - 1}, true};
        }
        amount -= available + 1;
        ++from.line.value;
        from.row = 0;
    }
}

std::expected<ShiftedPosition, TextLayoutFailure>
VisualTextView::backward(core::VisualPosition from, std::size_t amount)
{
    while (true)
    {
        const auto count = rows(from.line);
        if (!count)
        {
            return std::unexpected(count.error());
        }
        from.row = std::min(from.row, count.value() - 1);
        if (amount <= from.row)
        {
            return ShiftedPosition{core::VisualPosition{from.line, from.row - amount}, false};
        }
        if (from.line.value == 1)
        {
            return ShiftedPosition{core::VisualPosition{core::LineNumber{1}, 0}, true};
        }
        amount -= from.row + 1;
        --from.line.value;
        from.row = std::numeric_limits<std::size_t>::max();
    }
}

std::expected<core::VisualPosition, TextLayoutFailure>
VisualTextView::shifted(core::VisualPosition from, std::int64_t amount)
{
    return reached(from, amount).transform([](const ShiftedPosition &value) { return value.at; });
}

std::expected<ShiftedPosition, TextLayoutFailure> VisualTextView::reached(core::VisualPosition from,
                                                                          std::int64_t amount)
{
    from.line.value = std::clamp<std::size_t>(from.line.value, 1, state_.vim_text().line_count());
    const auto steps = magnitude(amount);
    // 制御文字の表示は最大6文字/byte。巨大な回数で全文書を歩かない。画面行の総数はこの上限より
    // 少ないので、ここへ来る送りは必ず端で止まる。
    const auto &composed = state_.composition();
    const auto composition = composed.has_value() ? composed.value().utf8.size() : 0;
    const auto maximum =
        state_.vim_text().size_bytes() * 6 + state_.vim_text().line_count() + composition;
    if (steps >= maximum)
    {
        if (amount < 0)
        {
            return ShiftedPosition{core::VisualPosition{core::LineNumber{1}, 0}, true};
        }
        return last().transform([](core::VisualPosition end)
                                { return ShiftedPosition{end, true}; });
    }
    return amount < 0 ? backward(from, steps) : forward(from, steps);
}

std::expected<core::VisualPosition, TextLayoutFailure>
VisualTextView::constrained(core::VisualPosition first, core::ScrollExtent extent)
{
    const auto normalized = shifted(first, 0);
    if (!normalized)
    {
        return std::unexpected(normalized.error());
    }
    switch (extent)
    {
    case core::ScrollExtent::last_line:
        return normalized;
    case core::ScrollExtent::filled_viewport:
        break;
    }
    // 残る論理行だけで画面が埋まるなら、文書末尾の文字組みは要らない。
    if (state_.vim_text().line_count() - normalized.value().line.value >=
        std::max<std::size_t>(state_.scroll().visible_lines, 1) - 1)
    {
        return normalized;
    }
    const auto end = last();
    if (!end)
    {
        return std::unexpected(end.error());
    }
    const auto highest =
        backward(end.value(), std::max<std::size_t>(state_.scroll().visible_lines, 1) - 1);
    if (!highest)
    {
        return std::unexpected(highest.error());
    }
    return highest.value().at < normalized.value() ? highest.value().at : normalized.value();
}

std::expected<std::size_t, TextLayoutFailure>
VisualTextView::distance(core::VisualPosition first, core::VisualPosition last, std::size_t limit)
{
    if (last.line.value - first.line.value >= limit)
    {
        return limit;
    }
    std::size_t result = 0;
    while (first.line < last.line)
    {
        const auto count = rows(first.line);
        if (!count)
        {
            return std::unexpected(count.error());
        }
        const auto step = count.value() - std::min(first.row, count.value() - 1);
        if (step >= limit - result)
        {
            return limit;
        }
        result += step;
        ++first.line.value;
        first.row = 0;
    }
    return result + std::min(last.row - first.row, limit - result);
}

std::expected<core::VisualPosition, TextLayoutFailure>
VisualTextView::followed_first(core::VisualPosition caret, core::ScrollFollow follow)
{
    const auto normalized = shifted(visual_first(state_.scroll()), 0);
    if (!normalized)
    {
        return std::unexpected(normalized.error());
    }
    const auto first = normalized.value();
    if (follow != core::ScrollFollow::minimal && !gridded())
    {
        const auto vim = vim_followed_first(caret, first, state_.scroll().first_visible,
                                            follow == core::ScrollFollow::vim_typed);
        if (!vim)
        {
            return std::unexpected(vim.error());
        }
        const std::optional<core::VisualPosition> &found = vim.value();
        if (found.has_value())
        {
            return found.value();
        }
    }
    return screen_followed_first(caret, first, follow);
}

// 画面行の追従（通常モード・格子・Vim の答えの窓でキャレットが見えないとき）。
std::expected<core::VisualPosition, TextLayoutFailure>
VisualTextView::screen_followed_first(core::VisualPosition caret, core::VisualPosition first,
                                      core::ScrollFollow follow)
{
    const auto height = std::max<std::size_t>(state_.scroll().visible_lines, 1);
    const auto limit = height * 2 + 1;
    const bool above = caret < first;
    const auto delta = above ? distance(caret, first, limit) : distance(first, caret, limit);
    if (!delta)
    {
        return std::unexpected(delta.error());
    }
    // 仮の先頭を画面 1 つ分だけ下げ、上へ遠く跳んだときの中央寄せ（(行数 - 1) / 2 行上）と余白
    // （scrolloff・#1041・高々行数）が仮の 1 行目で切れないようにする（#1100）。
    const auto margin = std::min(state_.settings().scrolloff, height);
    const core::LineNumber virtual_first{limit + 1 + height};
    const core::LineNumber virtual_caret{above ? virtual_first.value - delta.value()
                                               : virtual_first.value + delta.value()};
    const auto target = core::first_visible_with_margin(virtual_first, virtual_caret,
                                                        core::ViewportRows{height, margin}, follow);
    if (target == virtual_first)
    {
        return first;
    }
    return backward(caret, virtual_caret.value - target.value)
        .transform([](const ShiftedPosition &value) { return value.at; });
}

std::expected<std::size_t, TextLayoutFailure>
VisualTextView::measured_rows(std::vector<core::VimLineRows> &heights, core::LineNumber line)
{
    const auto found = std::ranges::lower_bound(heights, line.value, {},
                                                [](const auto &value) { return value.line.value; });
    if (found != heights.end() && found->line == line)
    {
        return found->rows;
    }
    const auto count = rows(line);
    if (!count)
    {
        return std::unexpected(count.error());
    }
    heights.insert(found, core::VimLineRows{line, count.value()});
    return count.value();
}

// core が問うた行だけを文字組みして呼び直す（ADR 0129 の要求と同じ形）。往復の上限は置かず、
// 測った行をもう一度問われたら契約の破れとして止める（ADR 0133 の追補 2026-10-18）。幅 0 の道は
// 問わず 1 行 1 画面行。
std::expected<core::LineNumber, TextLayoutFailure>
VisualTextView::vim_topline(core::LineNumber caret, core::LineNumber top,
                            std::vector<core::VimLineRows> &heights, bool walks)
{
    const auto height = std::max<std::size_t>(state_.scroll().visible_lines, 1);
    const core::VimToplineWindow window{
        top, height, state_.settings().scrolloff, {}, geometry_.width > 0, walks};
    for (;;)
    {
        auto asked = window;
        asked.rows = heights;
        const auto answer = core::vim_topline_redrawn(asked, caret, state_.vim_text().line_count());
        if (answer)
        {
            return answer.value();
        }
        const auto line = answer.error().line;
        if (std::ranges::binary_search(heights, line.value, {},
                                       [](const auto &value) { return value.line.value; }))
        {
            return std::unexpected(TextLayoutFailure::inconsistent);
        }
        const auto measured = measured_rows(heights, line);
        if (!measured)
        {
            return std::unexpected(measured.error());
        }
    }
}

// 先頭 top（段つき）の窓でキャレットの画面行が見えるか。行の高さは core が読んだ heights から
// 数え、載っていない行だけ文字組みする（独立レビュー R4-3）。
std::expected<bool, TextLayoutFailure>
VisualTextView::vim_caret_shown(std::vector<core::VimLineRows> &heights, core::VisualPosition top,
                                core::VisualPosition caret)
{
    if (caret < top)
    {
        return false;
    }
    const auto limit = std::max<std::size_t>(state_.scroll().visible_lines, 1) + top.row;
    std::size_t used = caret.row;
    for (core::LineNumber line = top.line; line < caret.line && used < limit; ++line.value)
    {
        const auto count = measured_rows(heights, line);
        if (!count)
        {
            return std::unexpected(count.error());
        }
        used += count.value();
    }
    return used < limit;
}

// 答えが今の先頭なら今の先頭（画面行の位置も）を保つ。答えの窓でキャレットの画面行が見えなければ
// 値を返さない。core へ渡す先頭 topline は本文の行数で切る前の値で、行単位の削除で本文の外に
// 残った先頭も Vim の w_topline と同じにそのまま数える（#1230・ADR 0019 の追補）。
std::expected<std::optional<core::VisualPosition>, TextLayoutFailure>
VisualTextView::vim_followed_first(core::VisualPosition caret, core::VisualPosition first,
                                   core::LineNumber topline, bool walks)
{
    std::vector<core::VimLineRows> heights;
    const auto top = vim_topline(caret.line, topline, heights, walks);
    if (!top)
    {
        return std::unexpected(top.error());
    }
    const auto candidate = top.value() == first.line ? first : core::VisualPosition{top.value(), 0};
    const auto shown = vim_caret_shown(heights, candidate, caret);
    if (!shown)
    {
        return std::unexpected(shown.error());
    }
    return shown.value() ? std::optional{candidate} : std::nullopt;
}

std::expected<ScrollState, TextLayoutFailure> VisualTextView::followed(core::TextCaret caret,
                                                                       core::ScrollFollow follow,
                                                                       core::ScrollExtent extent)
{
    const auto point = location(caret);
    if (!point)
    {
        return std::unexpected(point.error());
    }
    const auto requested =
        followed_first(core::VisualPosition{caret.position.line, point.value().row}, follow);
    const auto filled =
        constrained(visual_first(state_.scroll()), core::ScrollExtent::filled_viewport);
    if (!requested || !filled)
    {
        return std::unexpected(!requested ? requested.error() : filled.error());
    }
    const auto selected = filled.value() < visual_first(state_.scroll())
                              ? extent
                              : core::ScrollExtent::filled_viewport;
    const auto first = constrained(requested.value(), selected);
    if (!first)
    {
        return std::unexpected(first.error());
    }
    auto result = state_.scroll();
    result.first_visible = first.value().line;
    result.first_row = first.value().row;
    result.horizontal = horizontal_for(caret, point.value().x);
    return result;
}

// 格子は折り返すので横の送りは無い（ADR 0140 の決定 7）。巨大な行は折り返す設定でも横に
// 追う（ADR 0139 の決定 5）。
float VisualTextView::horizontal_for(core::TextCaret caret, float located) const
{
    if (!scrolls_horizontally(caret.position.line))
    {
        return 0;
    }
    const bool giant = giant_line_index(state_.vim_text(), caret.position.line) != nullptr;
    const auto width = static_cast<float>(std::max(geometry_.width - 3, 1));
    const auto x = std::max(located, 0.0F);
    return giant ? giant_horizontal(caret, x, width)
                 : std::clamp(state_.scroll().horizontal, std::max(x - width, 0.0F), x);
}

// 窓は錨の刻みで替わるので、前の送りはキャレットの窓の隣の窓からの相対かもしれない。前の送りと
// その読み替えのそれぞれを、キャレットが見える最も近い送りへ寄せ、動きの最も小さいものを採る
// （窓が替わっても画面は 1 字ぶんしか動かない・ADR 0139 の決定 5）。
float VisualTextView::giant_horizontal(core::TextCaret caret, float x, float width) const
{
    const auto before = state_.scroll().horizontal;
    const auto low = std::max(x - width, 0.0F);
    auto best = std::clamp(before, low, x);
    const auto &text = state_.vim_text();
    const auto *index = giant_line_index(text, caret.position.line);
    if (index == nullptr || caret.position.line != caret_.line || best == before)
    {
        return best;
    }
    const auto distance = [](float from, float to) { return from < to ? to - from : from - to; };
    auto movement = distance(before, best);
    const auto center = index->code_point_at(text, state_.selection().caret) /
                        core::giant_line_step * core::giant_line_step;
    const std::array<std::size_t, 2> neighbors{
        center + core::giant_line_step,
        center >= core::giant_line_step ? center - core::giant_line_step : center};
    for (const auto ordinal : neighbors)
    {
        const auto anchor = index->byte_at_code_point(text, caret.position.line, ordinal);
        const auto previous = giant_window_at(*index, text, caret.position.line, anchor).first;
        const auto shifted = before + window_x(previous.column, origin_, advance_);
        const auto target = std::clamp(shifted, low, x);
        if (distance(shifted, target) < movement)
        {
            best = target;
            movement = distance(shifted, target);
        }
    }
    return best;
}
} // namespace nenenib::application
