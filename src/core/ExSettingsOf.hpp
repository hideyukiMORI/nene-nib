#pragma once

#include "EditorSettings.hpp"
#include "ExAnswerKind.hpp"
#include "ExResult.hpp"
#include "ExWindowState.hpp"

#include <optional>

namespace nenenib::core
{
// Ex の答えを値へ写す 1 本（ADR 0206 の決定 5・#2326）。打った `:set` の道（controller）と `.nibrc`
// の重ね（nibrc_overlay）が同じ関数を通る。

// 答えの形（`.nibrc` の許しの表が読む）。命令の要求を持てば command、文書ごとの値は
// document_value、値を置かない答えは asked。
[[nodiscard]] ExAnswerKind ex_answer_kind(const ExResult &result) noexcept;

// 答えが保存する設定（保存する値が無ければ値なし）。`settings` の欄（あれば）か今の settings に、
// 字下げ・'whichwrap'（settings.v8 に保存する・ADR 0196 の 2026-12-09 の追補）と、controller が
// 答える値（`clipboard=` `lsp` `language=` の置く形）を重ねる。問い（show）は値を置かない。
[[nodiscard]] std::optional<EditorSettings> ex_settings_of(const ExResult &result,
                                                           const EditorSettings &settings);

// 答えを窓の記憶（設定に載らない Vim の状態と、settings の写しの字下げ・'whichwrap'）へ重ねた値。
[[nodiscard]] ExWindowState ex_window_of(const ExResult &result, ExWindowState window);
} // namespace nenenib::core
