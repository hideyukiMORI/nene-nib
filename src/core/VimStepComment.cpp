#include "VimStepDetail.hpp"

#include "CommentToggle.hpp"
#include "CommentTokens.hpp"
#include "Utf8.hpp"
#include "VimBlockEdit.hpp"
#include "VimReplaceBlock.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// `gc` の行コメントの切り替え（#1000・ADR 0165 の追補 A5）。付けるか外すかは core の
// comment_line_edits の 1 本（通常モードの Ctrl+/
// と同じ）で、ここは鍵の範囲の行を渡し、キャレットと 戻り先を決めるだけ。
namespace nenenib::core::detail
{
namespace
{
// 付ける編集が文書に足すバイト数（外す編集は足さない）。
[[nodiscard]] std::size_t growth_of(const std::vector<VimBlockEdit> &edits) noexcept
{
    std::size_t growth = 0;
    for (const VimBlockEdit &edit : edits)
    {
        growth += edit.utf8.size();
    }
    return growth;
}

// 編集を当てた後の最初の行の内容。編集は行の順なので、最初の行の分は頭から行の終わりまで。
[[nodiscard]] std::string edited_first_line(const TextBuffer &text, LineNumber first,
                                            const std::vector<VimBlockEdit> &edits)
{
    const std::size_t start = text.line_start(first).value;
    const std::string line = text.line_text(first);
    std::string result;
    std::size_t at = 0;
    for (const VimBlockEdit &edit : edits)
    {
        if (edit.range.begin.value > start + line.size())
        {
            break;
        }
        result.append(line, at, edit.range.begin.value - start - at);
        result += edit.utf8;
        at = edit.range.end.value - start;
    }
    result.append(line, at);
    return result;
}

// 書き換えた最初の行の最初の非空白（`>` と同じ Vim の beginline(BL_SOL | BL_FIX)）。空白だけの行は
// 最後の文字・空行は行頭。
[[nodiscard]] std::size_t first_non_blank_in(std::string_view line)
{
    std::size_t index = 0;
    while (index < line.size() && (line.at(index) == ' ' || line.at(index) == '\t'))
    {
        ++index;
    }
    return index == line.size() && index > 0 ? previous_code_point(line, Offset{index}).value
                                             : index;
}
} // namespace

VimStep commented(const VimState &state, const VimEditorView &view, CommentedLines lines,
                  Offset restore)
{
    const auto tokens = comment_tokens(view.language);
    if (!tokens.has_value())
    {
        return failed(cancelled(state), VimRepeatFailure::refused);
    }
    const TextBuffer &text = view.text;
    std::vector<VimBlockEdit> edits =
        comment_line_edits(text, lines.first, lines.second, tokens.value());
    if (edits.empty())
    {
        return VimStep{vim_resting_from(state, state.unnamed_register), VimNoEffect{}};
    }
    if (growth_of(edits) > count_room(text, view.document_limit))
    {
        return failed(cancelled(state), VimRepeatFailure::too_large);
    }
    const Offset caret{text.line_start(lines.first).value +
                       first_non_blank_in(edited_first_line(text, lines.first, edits))};
    return change_noted(restored_at(VimStep{vim_resting_from(state, state.unnamed_register),
                                            VimReplaceBlock{std::move(edits), caret}},
                                    restore),
                        VimChange::changed);
}
} // namespace nenenib::core::detail
