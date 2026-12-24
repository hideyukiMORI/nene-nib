#include "InputHistory.hpp"

#include <string>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
// before より前（古い方）で prefix から始まるいちばん新しい位置。
[[nodiscard]] std::optional<std::size_t> previous_match(const std::vector<HistoryEntry> &entries,
                                                        std::string_view prefix, std::size_t before)
{
    for (std::size_t index = before; index > 0; --index)
    {
        if (std::string_view(entries[index - 1].text).starts_with(prefix))
        {
            return index - 1;
        }
    }
    return std::nullopt;
}

// from から後ろ（新しい方）で prefix から始まるいちばん古い位置。
[[nodiscard]] std::optional<std::size_t> next_match(const std::vector<HistoryEntry> &entries,
                                                    std::string_view prefix, std::size_t from)
{
    for (std::size_t index = from; index < entries.size(); ++index)
    {
        if (std::string_view(entries[index].text).starts_with(prefix))
        {
            return index;
        }
    }
    return std::nullopt;
}

// Up の 1 歩（prefix は歩きを始めたときの入力）と Ctrl-P の 1 歩（prefix は空・Vim の
// cmdline_browse_history は K_UP / K_DOWN だけを接頭辞で絞る・#2192 の実測）。前が無ければ空
// （動かない・回り込まない）。
[[nodiscard]] std::optional<HistoryWalk> walked_back(const std::vector<HistoryEntry> &entries,
                                                     HistoryWalk walk, std::string_view prefix)
{
    const auto found = previous_match(entries, prefix, walk.at.value_or(entries.size()));
    if (!found.has_value())
    {
        return std::nullopt;
    }
    walk.at = found;
    return walk;
}

// Down の 1 歩。歩いていなければ空。次が無ければ位置を空にする（歩きを始めたときの入力に戻る）。
[[nodiscard]] std::optional<HistoryWalk> walked_forward(const std::vector<HistoryEntry> &entries,
                                                        HistoryWalk walk, std::string_view prefix)
{
    if (!walk.at.has_value())
    {
        return std::nullopt;
    }
    walk.at = next_match(entries, prefix, walk.at.value() + 1);
    return walk;
}

// 覚えた字を separator の行で読む形（Vim の getcmdline_int の「Correct for different
// separators」）。
// 逃がしていない前の区切りは新しい区切りに替え、逃がしていない新しい区切りは逃がす。`[` の中かは
// Vim も見ない（`a[/?]b` は `a[?\?]b`・実測）。
[[nodiscard]] std::string separated_as(const HistoryEntry &entry, char separator)
{
    if (separator == '\0' || entry.separator == separator)
    {
        return entry.text;
    }
    std::string text;
    text.reserve(entry.text.size());
    char before = '\0';
    for (const char letter : entry.text)
    {
        const bool escaped = before == '\\';
        before = letter;
        if (letter == entry.separator && !escaped)
        {
            text += separator;
            continue;
        }
        if (letter == separator && !escaped)
        {
            text += '\\';
        }
        text += letter;
    }
    return text;
}
} // namespace

InputHistory::InputHistory(std::shared_ptr<const std::vector<HistoryEntry>> entries)
    : entries_(std::move(entries))
{
}

InputHistory InputHistory::empty()
{
    return InputHistory(std::make_shared<const std::vector<HistoryEntry>>());
}

std::size_t InputHistory::size() const noexcept
{
    return entries_->size();
}

std::string_view InputHistory::at(std::size_t index) const
{
    return (*entries_)[index].text;
}

InputHistory InputHistory::remembered(std::string_view entry, char separator) const
{
    if (entry.empty() || (!entries_->empty() && entries_->back().text == entry &&
                          entries_->back().separator == separator))
    {
        return *this;
    }
    std::vector<HistoryEntry> next;
    const std::size_t kept = entries_->size() < limit ? entries_->size() : limit - 1;
    next.reserve(kept + 1);
    next.assign(entries_->end() - static_cast<std::ptrdiff_t>(kept), entries_->end());
    next.push_back(HistoryEntry{std::string{entry}, separator});
    return InputHistory(std::make_shared<const std::vector<HistoryEntry>>(std::move(next)));
}

std::optional<HistoryWalk> InputHistory::stepped(const InputText &typed,
                                                 const std::optional<HistoryWalk> &walk,
                                                 CommandEdit direction) const
{
    HistoryWalk next = walk.value_or(HistoryWalk{typed, std::nullopt});
    const std::string prefix = next.origin.text;
    switch (direction)
    {
    case CommandEdit::history_previous:
        return walked_back(*entries_, std::move(next), prefix);
    case CommandEdit::history_next:
        return walked_forward(*entries_, std::move(next), prefix);
    case CommandEdit::history_older:
        return walked_back(*entries_, std::move(next), {});
    case CommandEdit::history_newer:
        return walked_forward(*entries_, std::move(next), {});
    case CommandEdit::line_start:
    case CommandEdit::line_end:
    case CommandEdit::word_left:
    case CommandEdit::word_right:
    case CommandEdit::register_paste:
    case CommandEdit::cursor_big_word:
    case CommandEdit::left:
    case CommandEdit::right:
    case CommandEdit::home:
    case CommandEdit::end:
    case CommandEdit::backspace:
    case CommandEdit::erase:
    case CommandEdit::erase_word:
    case CommandEdit::erase_to_start:
    case CommandEdit::complete_next:
    case CommandEdit::complete_previous:
    case CommandEdit::page_previous:
    case CommandEdit::page_next:
    case CommandEdit::list_first:
    case CommandEdit::list_last:
        return std::nullopt;
    }
    std::unreachable();
}

InputText InputHistory::shown(const HistoryWalk &walk, char separator) const
{
    if (!walk.at.has_value())
    {
        return walk.origin;
    }
    std::string text = separated_as((*entries_)[walk.at.value()], separator);
    const Offset caret{text.size()};
    return InputText{std::move(text), caret};
}
} // namespace nenenib::core
