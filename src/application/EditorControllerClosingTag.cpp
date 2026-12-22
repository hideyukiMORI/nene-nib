// 閉じタグの自動挿入の通常モード（#2128 の段 3・#2419・ADR 0209 の段 3 の追補）と Vim の INSERT
// （段 4・#2429・段 4 の追補）。入口は typed_character の 1 本で、判定は core::closing_tag_for の
// 1 本。ここは安い断りの順と、キャレットの周りの切り出しと、答えを本文に入れる所だけを持つ。
#include "EditorController.hpp"

#include "ClosingTag.hpp"
#include "ClosingTagClose.hpp"
#include "ClosingTagInsert.hpp"
#include "ClosingTagName.hpp"
#include "ClosingTagRequest.hpp"
#include "ClosingTagVimKeys.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorFeature.hpp"
#include "EditorState.hpp"
#include "FeatureCosts.hpp"
#include "GiantLineWindow.hpp"
#include "Language.hpp"
#include "LineNumber.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "ScopedValue.hpp"
#include "SelectionAnchoring.hpp"
#include "TextBuffer.hpp"
#include "Utf8.hpp"
#include "VimKey.hpp"
#include "VimKeySource.hpp"
#include "VimMode.hpp"
#include "VimState.hpp"
#include "VimStep.hpp"

#include <algorithm>
#include <cstddef>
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
// キャレットの手前の窓（頭の行と、その行頭からキャレットまでの字）。最大 limit バイトを読み、
// 頭は行の頭に揃える（core::closing_tag_window_head・行の頭は字の途中にならない）。窓の中に行の
// 頭が無ければキャレットの行の頭から読む（巨大でない行だけが来る）。頭の行が巨大なら（字句の状態を
// 求められない）頭を次の行の頭へ進める。キャレットの行は巨大でないので、進めるのはその行まで。
using TagWindow = std::pair<core::LineNumber, std::string>;

[[nodiscard]] TagWindow tag_window(const core::TextBuffer &text, core::Offset caret,
                                   std::size_t limit)
{
    const core::Offset from{caret.value - std::min(caret.value, limit)};
    std::string read = text.text_range(from, caret);
    const bool line_head = text.line_start(text.line_containing(from)) == from;
    const auto head = core::closing_tag_window_head(read, line_head);
    const core::LineNumber caret_line = text.line_containing(caret);
    if (!head.has_value())
    {
        return TagWindow{caret_line, text.text_range(text.line_start(caret_line), caret)};
    }
    core::LineNumber line = text.line_containing(core::Offset{from.value + head.value()});
    while (line.value < caret_line.value && giant_line_index(text, line) != nullptr)
    {
        line = core::LineNumber{line.value + 1U};
    }
    read.erase(0, text.line_start(line).value - from.value);
    return TagWindow{line, std::move(read)};
}

// 打った `/` の手前の 1 バイトが `<` か（`</` でなければ窓を写さずに断る・URL の `//` など）。
[[nodiscard]] bool after_angle(const core::TextBuffer &text, core::Offset caret)
{
    return caret.value >= 2U &&
           text.text_range(core::Offset{caret.value - 2U}, caret) == std::string_view{"</"};
}

// キャレットから行の終わりまで（最大 closing_tag_after_limit バイト・字の途中で切らない）。
[[nodiscard]] std::string tag_after(const core::TextBuffer &text, core::Offset caret)
{
    const core::Offset line_end = text.line_end(text.line_containing(caret));
    std::string after = text.text_range(
        caret, core::Offset{std::min(line_end.value, caret.value + core::closing_tag_after_limit)});
    after.resize(core::whole_code_points(after));
    return after;
}

// 閉じタグを入れるモードか: 通常モードは IME の確定でない打鍵、Vim は INSERT で矩形の INSERT でない
// とき（`<C-v>…I` `A` の字は Esc でほかの行へ写る・Emmet と自分のスニペットと同じ断り）。
[[nodiscard]] bool closing_mode(const EditorState &state, bool by_ime)
{
    if (state.mode() != core::EditMode::vim)
    {
        return !by_ime;
    }
    const core::VimState &vim = state.vim();
    return vim.mode == core::VimMode::insert && !vim.block_insert.has_value();
}
} // namespace

bool EditorController::closing_tag_watched() const noexcept
{
    return core::closing_tag_syntax(state_.language()).has_value() &&
           core::feature_enabled(state_.settings(), core::EditorFeature::close_tag);
}

// 断りの順（採用案 §5 の速さ）: 打った字がちょうど `>` か `/` の 1 字（ほかの打鍵はここで終わる）→
// 閉じタグを入れるモード（closing_mode・Vim の IME の確定は打った鍵の道を通らない）→ 言語 →
// スイッチ。窓と字句器はこの後。
bool EditorController::completed_closing_tag(std::string_view typed)
{
    const bool vim = state_.mode() == core::EditMode::vim;
    if ((typed != ">" && typed != "/") || !closing_mode(state_, typed_by_ime_) ||
        !closing_tag_watched())
    {
        return false;
    }
    const auto tag = closing_tag_at_caret(typed);
    if (!tag.has_value())
    {
        return false;
    }
    if (vim)
    {
        vim_closing_tag(tag.value());
        return std::holds_alternative<core::ClosingTagName>(tag.value());
    }
    // 1 回の置き換えを別の undo の単位で入れる（Ctrl+Z の 1 回目で閉じタグだけ消える・決定 4）。
    const core::Offset caret = state_.selection().caret;
    replace(
        core::OffsetRange{caret, caret},
        std::visit([](const auto &insert) -> std::string_view { return insert.text; }, tag.value()),
        core::EditBoundary::separate);
    if (std::holds_alternative<core::ClosingTagName>(tag.value()))
    {
        return true;
    }
    move_caret_to(caret, core::SelectionAnchoring::collapse);
    return false;
}

// 鍵の列は打った鍵でないので、engine は録画に積まない（vim_key_recorded_in_macro）。録画中なら
// 流した後に同じ列を打った字として足す（D110 の補完の確定と同じ書き手・D181 の 1）。再生の中は
// typed_watch_ が立たないのでここへ来ない（`.` `@a` `:normal!` は録った字をそのまま流す）。
void EditorController::vim_closing_tag(const core::ClosingTagInsert &tag)
{
    const std::vector<core::VimKey> keys = core::closing_tag_vim_keys(tag);
    {
        const ScopedValue<core::VimKeySource> source{unit_source_, core::VimKeySource::mapped};
        for (const core::VimKey &key : keys)
        {
            static_cast<void>(deliver_vim_key(key));
        }
    }
    if (replay_depth_.has_value() || !state_.vim().macro_recording.has_value())
    {
        return;
    }
    core::VimState vim = state_.vim();
    core::vim_macro_typed(vim, keys);
    state_ = state_.with_vim(std::move(vim));
}

// 続きの断り: 巨大な行（場所を見分けられない・行を写さない）→ `<` の後でない `/`（窓を写さない）→
// 手前の字だけで決まる断り（core::closing_tag_possible）。字句器を通すのはその後。`>` は 4 KiB、
// `</` は 64 KiB の窓を読む。言語は `:syntax off`
// でも文書の言語で読む（色を消しても閉じタグは入る）。 窓の頭の行が巨大なら tag_window
// が頭を次の行へ進める。
std::optional<core::ClosingTagInsert>
EditorController::closing_tag_at_caret(std::string_view typed) const
{
    const core::TextBuffer &text = state_.text();
    const core::Offset caret = state_.selection().caret;
    const bool slash = typed == "/";
    if (giant_line_index(text, text.line_containing(caret)) != nullptr ||
        (slash && !after_angle(text, caret)))
    {
        return std::nullopt;
    }
    const TagWindow window = tag_window(
        text, caret, slash ? core::closing_tag_scan_limit : core::closing_tag_open_limit);
    if (!window.second.ends_with(typed) || !core::closing_tag_possible(window.second))
    {
        return std::nullopt;
    }
    ++markup_place_lexes_;
    const core::Language language = state_.language();
    const std::string after = tag_after(text, caret);
    return core::closing_tag_for(core::ClosingTagRequest{
        window.second, line_lex_begin(language, window.first), after, language});
}
} // namespace nenenib::application
