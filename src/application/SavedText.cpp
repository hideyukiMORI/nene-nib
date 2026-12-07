#include "SavedText.hpp"

#include "Edit.hpp"
#include "Offset.hpp"

namespace nenenib::application
{
namespace
{
// 1 単位を戻した本文（controller の undo_edit と同じ当て方）。
[[nodiscard]] core::TextBuffer undone_text(const core::TextBuffer &text, const core::Edit &edit)
{
    const core::Offset end{edit.at.value + edit.inserted.size()};
    return text.replaced(edit.at, end, edit.removed);
}

// 1 単位をやり直した本文（controller の redo_edit と同じ当て方）。
[[nodiscard]] core::TextBuffer redone_text(const core::TextBuffer &text, const core::Edit &edit)
{
    const core::Offset end{edit.at.value + edit.removed.size()};
    return text.replaced(edit.at, end, edit.inserted);
}
} // namespace

std::optional<core::TextBuffer> saved_text_of(const core::TextBuffer &text,
                                              const core::EditHistory &history,
                                              std::optional<std::size_t> saved)
{
    if (!saved.has_value())
    {
        return std::nullopt;
    }
    core::TextBuffer walked = text;
    core::EditHistory at = history;
    while (at.content_position() > saved.value())
    {
        const auto edit = at.undo();
        if (!edit)
        {
            return std::nullopt;
        }
        walked = undone_text(walked, edit.value());
        at = at.undone();
    }
    while (at.content_position() < saved.value())
    {
        const auto edit = at.redo();
        if (!edit)
        {
            return std::nullopt;
        }
        walked = redone_text(walked, edit.value());
        at = at.redone();
    }
    return walked;
}
} // namespace nenenib::application
