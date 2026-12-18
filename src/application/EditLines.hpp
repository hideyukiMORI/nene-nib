#pragma once

#include "FormattingPieces.hpp"
#include "ReloadedBytes.hpp"
#include "VimLineMarks.hpp"

#include <variant>

namespace nenenib::application
{
// replace がマーク（ともう 1 つの枠）を直す形。行の規則（VimLineMarks）・編集の列
// （FormattingPieces・整形 #1997 のレビュー R1・矩形 #1361 も apply_pieces から・#2243）・読み直し
// （ReloadedBytes・Vim の eol の足し引きを通さない・ADR 0202 の 2026-12-07 の追補 2）。
using EditLines = std::variant<core::VimLineMarks, FormattingPieces, ReloadedBytes>;
} // namespace nenenib::application
