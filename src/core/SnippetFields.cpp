#include "SnippetFields.hpp"

#include <cstddef>

namespace nenenib::core
{
namespace
{
// 位置 at を delta バイトずらす（delta は負でもよい・結果は at
// の前の編集の始まりより前にならない）。
[[nodiscard]] Offset shifted(Offset at, std::ptrdiff_t delta) noexcept
{
    return Offset{static_cast<std::size_t>(static_cast<std::ptrdiff_t>(at.value) + delta)};
}

// 編集で後ろの位置がずれる量。
[[nodiscard]] std::ptrdiff_t delta_of(OffsetRange edited, std::size_t inserted) noexcept
{
    return static_cast<std::ptrdiff_t>(inserted) -
           static_cast<std::ptrdiff_t>(edited.end.value - edited.begin.value);
}

// 今の場所 current より前に在る場所か（同じ位置の空の場所は order で決める）。
[[nodiscard]] bool lies_before(const SnippetField &field, const SnippetField &current) noexcept
{
    const OffsetRange &range = field.range;
    const Offset begin = current.range.begin;
    return range.end.value < begin.value ||
           (range.end == begin && (range.begin.value < begin.value || field.order < current.order));
}

// 今の場所 current より後ろに在る場所か（同じ位置の空の場所は order で決める）。
[[nodiscard]] bool lies_after(const SnippetField &field, const SnippetField &current) noexcept
{
    const OffsetRange &range = field.range;
    const Offset end = current.range.end;
    return range.begin.value > end.value ||
           (range.begin == end && (range.end.value > end.value || field.order > current.order));
}

// 今の場所の中の場所の端 at（編集の前なら残り、後ろならずれ、消えた所なら入れた字の終わり）。
[[nodiscard]] Offset inner_end(Offset at, OffsetRange edited, std::size_t inserted) noexcept
{
    if (at.value <= edited.begin.value)
    {
        return at;
    }
    if (at.value >= edited.end.value)
    {
        return shifted(at, delta_of(edited, inserted));
    }
    return Offset{edited.begin.value + inserted};
}

[[nodiscard]] SnippetField moved_field(const SnippetField &field, const SnippetField &current,
                                       OffsetRange edited, std::size_t inserted) noexcept
{
    const OffsetRange &range = field.range;
    const std::ptrdiff_t delta = delta_of(edited, inserted);
    if (lies_before(field, current))
    {
        return field;
    }
    if (lies_after(field, current))
    {
        return SnippetField{OffsetRange{shifted(range.begin, delta), shifted(range.end, delta)},
                            field.order};
    }
    if (range.begin.value <= current.range.begin.value &&
        range.end.value >= current.range.end.value)
    {
        return SnippetField{OffsetRange{range.begin, shifted(range.end, delta)}, field.order};
    }
    return SnippetField{OffsetRange{inner_end(range.begin, edited, inserted),
                                    inner_end(range.end, edited, inserted)},
                        field.order};
}
} // namespace

std::vector<SnippetField> snippet_fields_at(std::span<const LspSnippetStop> stops, Offset at)
{
    std::vector<SnippetField> fields;
    fields.reserve(stops.size());
    for (const LspSnippetStop &stop : stops)
    {
        fields.push_back(SnippetField{
            OffsetRange{Offset{at.value + stop.begin}, Offset{at.value + stop.end}}, stop.order});
    }
    return fields;
}

std::optional<std::vector<SnippetField>> snippet_fields_edited(std::span<const SnippetField> fields,
                                                               std::size_t current,
                                                               OffsetRange edited,
                                                               std::size_t inserted)
{
    if (current >= fields.size())
    {
        return std::nullopt;
    }
    const SnippetField now = fields[current];
    if (edited.begin.value < now.range.begin.value || edited.end.value > now.range.end.value)
    {
        return std::nullopt;
    }
    const std::ptrdiff_t delta = delta_of(edited, inserted);
    std::vector<SnippetField> moved;
    moved.reserve(fields.size());
    for (std::size_t index = 0; index < fields.size(); ++index)
    {
        moved.push_back(index == current ? SnippetField{OffsetRange{now.range.begin,
                                                                    shifted(now.range.end, delta)},
                                                        now.order}
                                         : moved_field(fields[index], now, edited, inserted));
    }
    return moved;
}

std::optional<std::vector<SnippetField>>
snippet_fields_aside(std::span<const SnippetField> fields, OffsetRange edited, std::size_t inserted)
{
    const auto touched = [edited](const SnippetField &field)
    {
        const OffsetRange &range = field.range;
        return (edited.begin.value < range.end.value && range.begin.value < edited.end.value) ||
               (range.begin.value < edited.begin.value && edited.begin.value < range.end.value);
    };
    const std::ptrdiff_t delta = delta_of(edited, inserted);
    std::vector<SnippetField> moved;
    moved.reserve(fields.size());
    for (const SnippetField &field : fields)
    {
        if (touched(field))
        {
            return std::nullopt;
        }
        const OffsetRange &range = field.range;
        moved.push_back(
            range.begin.value < edited.end.value
                ? field
                : SnippetField{OffsetRange{shifted(range.begin, delta), shifted(range.end, delta)},
                               field.order});
    }
    return moved;
}

std::optional<std::size_t> snippet_field_holding(std::span<const SnippetField> fields,
                                                 std::size_t current, Offset caret)
{
    const auto holds = [caret](const SnippetField &field)
    { return field.range.begin.value <= caret.value && caret.value <= field.range.end.value; };
    if (current < fields.size() && holds(fields[current]))
    {
        return current;
    }
    for (std::size_t index = 0; index < fields.size(); ++index)
    {
        if (holds(fields[index]))
        {
            return index;
        }
    }
    return std::nullopt;
}
} // namespace nenenib::core
