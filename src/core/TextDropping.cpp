#include "TextDropping.hpp"

#include "Selection.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <string>
#include <utility>

namespace nenenib::core
{
std::optional<TextDrop> text_dropped(OffsetRange grabbed, std::string_view moved, Offset drop,
                                     TextDropKind kind)
{
    const std::size_t length = moved.size();
    const bool inside = grabbed.begin.value <= drop.value && drop.value <= grabbed.end.value;
    if (is_empty(grabbed) || length != grabbed.end.value - grabbed.begin.value || inside)
    {
        return std::nullopt;
    }
    VimBlockEdit inserted{OffsetRange{drop, drop}, std::string(moved)};
    switch (kind)
    {
    // 複写は掴んだ区間に触れないので、drop の前後どちらでも入れた所がそのまま選択になる。
    case TextDropKind::copy:
        return TextDrop{{std::move(inserted)}, Selection{drop, Offset{drop.value + length}}};
    case TextDropKind::move:
        break;
    }
    VimBlockEdit removed{grabbed, std::string{}};
    if (drop.value < grabbed.begin.value)
    {
        return TextDrop{{std::move(inserted), std::move(removed)},
                        Selection{drop, Offset{drop.value + length}}};
    }
    // 後ろへ動かすと、消した分だけ入れる位置が前へずれる。
    return TextDrop{{std::move(removed), std::move(inserted)},
                    Selection{Offset{drop.value - length}, drop}};
}
} // namespace nenenib::core
