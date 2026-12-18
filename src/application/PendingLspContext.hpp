#pragma once

#include "LspCompletionContext.hpp"
#include "LspEditContext.hpp"
#include "LspNoteContext.hpp"
#include "LspRequestContext.hpp"

#include <variant>

namespace nenenib::application
{
// 答えを待つ要求の文脈の閉じた和型（ADR 0190 の決定 1）。initialize と shutdown は文脈なし
// （monostate）、hover と定義へは LspRequestContext、補完は LspCompletionContext、答えが
// `WorkspaceEdit` の要求（名前の変更・#2004・クイックフィックスと resolve と命令の実行・#2005）は
// LspEditContext、選んでいる補完の行の説明の resolve（#2347）は LspNoteContext（確定の時の resolve
// は文脈なし）。
using PendingLspContext = std::variant<std::monostate, LspRequestContext, LspCompletionContext,
                                       LspEditContext, LspNoteContext>;
} // namespace nenenib::application
