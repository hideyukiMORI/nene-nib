#include "FormattedUnit.hpp"

#include "PaneOffsets.hpp"

#include <optional>
#include <string>

namespace nenenib::application
{
core::Offset unit_offset(const FormattedUnit &unit, const core::Edit &edit,
                         core::HistoryDirection direction, core::Offset at)
{
    std::optional<core::Offset> landed;
    // 通り過ぎた置き換えの差は、最後に通った置き換えの終わり（前と後の本文の上）で持つ。
    core::Offset passed_end{0};
    core::Offset placed_end{0};
    each_unit_piece(unit, edit, direction,
                    [&](core::OffsetRange range, std::string_view inserted, core::Offset placed)
                    {
                        landed = core::offset_at_piece(at, range, inserted, placed);
                        passed_end = range.end;
                        placed_end = core::Offset{placed.value + inserted.size()};
                        return !landed.has_value();
                    });
    if (landed.has_value())
    {
        return landed.value();
    }
    return core::Offset{at.value - passed_end.value + placed_end.value};
}

namespace
{
// 今の本文の上の区間 range の本文（redo は単位の removed・undo は inserted の切れ端・どちらも単位の
// 始まりからの位置）。
[[nodiscard]] std::string_view
current_text(const core::Edit &edit, core::HistoryDirection direction, core::OffsetRange range)
{
    const std::string_view current = direction == core::HistoryDirection::redo
                                         ? std::string_view{edit.removed}
                                         : std::string_view{edit.inserted};
    return current.substr(range.begin.value - edit.at.value, range.end.value - range.begin.value);
}

[[nodiscard]] bool has_newline(std::string_view text) noexcept
{
    return text.find('\n') != std::string_view::npos;
}
} // namespace

bool unit_moves_lines(const FormattedUnit &unit, const core::Edit &edit,
                      core::HistoryDirection direction)
{
    bool moves = false;
    each_unit_piece(unit, edit, direction,
                    [&](core::OffsetRange range, std::string_view inserted, core::Offset /*placed*/)
                    {
                        moves = has_newline(current_text(edit, direction, range)) ||
                                has_newline(inserted);
                        return !moves;
                    });
    return moves;
}

std::vector<core::VimBlockEdit> unit_pieces(const FormattedUnit &unit, const core::Edit &edit,
                                            core::HistoryDirection direction, bool lines_only)
{
    std::vector<core::VimBlockEdit> pieces;
    each_unit_piece(unit, edit, direction,
                    [&](core::OffsetRange range, std::string_view inserted, core::Offset /*placed*/)
                    {
                        if (!lines_only || has_newline(current_text(edit, direction, range)) ||
                            has_newline(inserted))
                        {
                            pieces.push_back(core::VimBlockEdit{range, std::string(inserted)});
                        }
                        return true;
                    });
    return pieces;
}
} // namespace nenenib::application
