#pragma once

#include "DisplayLanguage.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "GuideContext.hpp"
#include "GuideEntry.hpp"
#include "VimKeysChoice.hpp"

#include <array>

namespace nenenib::core
{
struct OperationGuide
{
    GuideContext context;
    std::array<GuideEntry, 3> entries;
};

// 非表示なら鍵文字列を構築しない。本文・ステータスは同じ3操作の表示値を読む。名前は language の
// 文（#1019）。keys は重なる鍵の答えで、見せる鍵だけが変わる（ADR 0210）。
[[nodiscard]] OperationGuide operation_guide(GuideContext context, EditMode mode,
                                             DisplayLanguage language,
                                             VimKeysChoice keys = VimKeysChoice::vim);

// 操作 1 つの案内の表示値（鍵は shown_chord・名前は operation_text の表）。本文とステータスの案内と
// 起動画面の鍵の節（ADR 0172 の決定 2 の (d)）が同じ 1 本を使う。
[[nodiscard]] GuideEntry operation_guide_entry(EditorOperation operation, EditMode mode,
                                               DisplayLanguage language,
                                               VimKeysChoice keys = VimKeysChoice::vim);
} // namespace nenenib::core
