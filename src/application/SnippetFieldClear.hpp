#pragma once

#include "OffsetRange.hpp"

namespace nenenib::application
{
// Vim の INSERT で「まだ触っていない場所」の既定の字を消す 1 歩（#2258）。鍵ではないので engine は
// vim_snippet_field_cleared で受け、`.` とマクロの記録に積まない（補完の行のクリックの
// CompletionChoice と同じ道）。
struct SnippetFieldClear
{
    core::OffsetRange range;
};
} // namespace nenenib::application
