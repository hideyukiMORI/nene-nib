#pragma once

#include "VimMarks.hpp"

#include <array>
#include <optional>
#include <string>

namespace nenenib::core
{
// `:delm[arks] {字・範囲}` と `:delmarks!` の 1 命令（#1932・ADR 0197 の決定 5）。evaluate_ex が
// 字面を左から読んだ値で、マークを消すのは controller が vim_marks_deleted の 1 本へ渡す。named は
// 消す a〜z、last_change は `.`、last_insert は `^`。every は `:delmarks!`（Vim の clrallmarks・
// a〜z と `.` と `^` と変更の列を消す・実測）。refused は Vim が E475
// で止まった所から後ろの字面で、 Vim と同じくそこより前の字はもう消してある（実測 `:delmarks b x-a`
// は b を消して E475）。どの 値も単独で妥当なので公開 aggregate（CPP-003）。
struct ExDelmarksRequest
{
    std::array<bool, vim_mark_count> named{};
    bool last_change = false;
    bool last_insert = false;
    bool every = false;
    std::optional<std::string> refused = std::nullopt;
};
} // namespace nenenib::core
