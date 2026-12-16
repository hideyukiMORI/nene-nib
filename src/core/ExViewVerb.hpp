#pragma once

#include <cstdint>

namespace nenenib::core
{
// 状態を見るだけの Ex と鍵（#2193 の段 2・ADR 0197 の 2026-12-16 の追補）。registers・jumps・
// changes・messages は Ctrl+P の面の一覧（`:reg` `:di` と `:ju` `:changes` `:mes`）、
// clear_messages は `:mes clear`、file・ascii・working_folder は 1 行の知らせ（`:f` と `Ctrl-G`・
// `:as` と `ga`・`:pw`）。本文・キャレット・undo の単位は動かさない。写すのは controller の
// run_view_request の 1 本。値が増えたら写す switch が落ちる（CPP-002）。
enum class ExViewVerb : std::uint8_t
{
    registers,
    jumps,
    changes,
    messages,
    clear_messages,
    file,
    ascii,
    working_folder
};
} // namespace nenenib::core
