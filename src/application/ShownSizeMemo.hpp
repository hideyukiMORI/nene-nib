#pragma once

#include "AutosaveId.hpp"
#include "Selection.hpp"
#include "VimMode.hpp"
#include "VimWantedColumn.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace nenenib::application
{
// showcmd の VISUAL の大きさの覚え（#2356 のレビュー・Zen の字数の覚え ZenCharacterCount
// と同じ置き方）。 document はタブの退避番号、revision はその文書の
// EditHistory::revision()、selection と mode と wanted は数えたときの選択・Vim
// のモード・狙う桁（`$` の希望）。どれかが変わったときだけ数え直し、 ほかの
// frame（キャレットの点滅・送り）はこの size を読む。
struct ShownSizeMemo
{
    AutosaveId document;
    std::size_t revision;
    core::Selection selection;
    core::VimMode mode;
    std::optional<core::VimWantedColumn> wanted;
    std::string size;
};
} // namespace nenenib::application
