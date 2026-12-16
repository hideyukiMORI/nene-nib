#pragma once

#include <cstdint>

namespace nenenib::core
{
// 次の鍵で完成するNORMAL/VISUAL命令の閉じた接頭辞（ADR 0027 / 0029）。q と @ は次の鍵が
// マクロのレジスタの名前（ADR 0046 の決定 2・3）。quote は `"` で、次の鍵が書き先と読み元の
// レジスタの名前（ADR 0048 の決定 2）。z は横送りの鍵（ADR 0145 の決定 5）。window_command は
// `Ctrl-w` で、次の鍵が窓の命令（ADR 0148 の決定 7）。
enum class VimPrefix : std::uint8_t
{
    g,
    r,
    q,
    at,
    quote,
    z,
    window_command,
    // `m` `'` `` ` ``。次の鍵がマークの名前（ADR 0152 の決定 3）。
    mark,
    mark_line,
    mark_exact,
    // INSERT の `Ctrl-r`。次の鍵が挿し込むレジスタの名前（#1040）。
    insert_register,
    // INSERT の `Ctrl-g`。次の鍵が `u` なら undo の区切り、ほかは何もしない（#2193 の段 2）。
    insert_control_g,
    // `[` と `]`（#1939 で分けた）。次の 1 鍵を取って失敗する（族は未実装・#1334）。`[d` `]d` は
    // 失敗のまま診断の跳びの効果を添える。
    bracket_back,
    bracket_forward,
    // `\` の 1 回目と 2 回目。2 回目の次の鍵がイージーモーションの動作（ADR 0163 の決定 1）。
    leader,
    leader_leader,
    // `gr`（#1947）。次の鍵が `r` なら参照の問い、`n`
    // なら名前の変更の問い（#2004）、`a` ならクイックフィックスの問い（#2005）、ほかは失敗する。
    g_references,
    // `Z`（#2190）。次の鍵が `Z` なら `:x`、`Q` なら `:q!` と同じ道、ほかは失敗する。
    zet
};
} // namespace nenenib::core
