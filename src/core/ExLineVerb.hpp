#pragma once

#include <cstdint>

namespace nenenib::core
{
// 行を相手にする Ex の命令（ADR 0168 の決定 1・段 3a・#2193 の段 1）。`:d[elete]` `:y[ank]` と、
// `:m[ove]` `:t` `:co[py]` `:j[oin]` `:>` `:<` `:pu[t]` と `:ret[ab][!]`（#2231）と、`:k`
// `:ma[rk]`・
// `:go[to]`・`:ce[nter]` `:le[ft]` `:ri[ght]`（#2320・#2193 の段 3）と `:sor[t]`（#2435）。閉じた
// enum なので、命令が 増えたら engine の写し先が落ちる（CPP-002）。
enum class ExLineVerb : std::uint8_t
{
    delete_lines,
    yank_lines,
    move_lines,
    copy_lines,
    join_lines,
    shift_right,
    shift_left,
    put_lines,
    retab_lines,
    mark_line,
    goto_byte,
    center_lines,
    left_lines,
    right_lines,
    sort_lines
};
} // namespace nenenib::core
