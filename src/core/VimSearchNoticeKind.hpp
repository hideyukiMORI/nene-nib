#pragma once

#include <cstdint>

namespace nenenib::core
{
// 検索が出す報せの閉じた一覧（ADR 0032 の決定 5）。文言は vim_search_message 1 か所だけが持ち、
// Vim にある報せは Vim の文言そのまま、未対応構文の拒否だけが本実装の文言である。
enum class VimSearchNoticeKind : std::uint8_t
{
    // E486: Pattern not found: <pattern>
    pattern_not_found,
    // E35: No previous regular expression
    no_previous_pattern,
    // E348: No string under cursor（`*` / `#` の語が無い）
    no_word_under_cursor,
    // search hit BOTTOM, continuing at TOP
    wrapped_to_top,
    // search hit TOP, continuing at BOTTOM
    wrapped_to_bottom,
    // E385: Search hit BOTTOM without match for: <pattern>（'nowrapscan' の前向き・#1561）
    hit_bottom_without_match,
    // E384: Search hit TOP without match for: <pattern>（'nowrapscan' の後ろ向き・#1561）
    hit_top_without_match,
    // E386: Expected '?' or '/' after ';'（`/foo/;` の後ろ・#2469）
    expected_chained_search,
    // 未対応の構文の拒否（Vim には無い報せ）
    unsupported_pattern,
    // `:s` の族（ADR 0168 の決定 5）。N substitution(s) on M line(s)（置き換えが 3
    // つ以上のときだけ・ Vim の 'report' の既定 2）と、`n` の N match(es) on M
    // line(s)（いつも）。数は count と lines。
    substitutions,
    matches,
    // E33: No previous substitute regular expression（前の置換が無い `:s` `:&` `&` `:~`）
    no_previous_substitute,
    // E16: Invalid range（範囲が本文の外・ADR 0168 の決定 1）
    invalid_range,
    // E481: No range allowed（範囲を取らない命令の番地・#2343）
    no_range_allowed,
    // E20: Mark not set（範囲のマークが無い）
    mark_not_set,
    // E493: Backwards range given（範囲が逆向き・Vim の :normal の中の答え）
    backwards_range,
    // E939: Positive count required（`e` の無い回数 0・`e` があれば Vim は黙って何もしない・実測）
    positive_count,
    // E363: pattern uses more memory than 'maxmempattern'（群の範囲を引く道の升の数の上限を超える
    // 当たり・ADR 0168 の追補 13。本文は変えない）
    pattern_too_complex,
    // `:s///c` の問いを再生（`.`・`@`）の中では開かない（Vim には無い報せ・ADR 0168 の決定 6 の
    // 段 2a の限界）。Vim は後ろの鍵を答えとして読むが、Nib は再生を打ち切る。
    confirm_in_replay,
    // オペレータ待ちの `:s///c`（`d:s/a/X/gc`）は問いを開かない（Vim には無い報せ・ADR 0168 の
    // 段 2a の追補 13）。Vim は問いが終わってからオペレータを閉じるが、Nib は断る。
    confirm_with_operator,
    // `:g` の中の `:s///c`（`:g/a/s//X/c`・`c` を引き継ぐ `:g/a/&&`）は問いを開かない（Vim には無い
    // 報せ・ADR 0168 の段 3a の追補）。Vim は当たりごとに問うが、Nib は断る（問う形は #1744）。
    confirm_in_global,
    // `:d` `:g/pat/d` が消した行の数（ADR 0168 の段 3a・Vim の msgmore）。N fewer lines（'report'
    // の 既定 2 を超えたときだけ）。数は count。
    fewer_lines,
    // `:y` が写した行の数（Vim の op_yank）。N lines yanked と、名指しなら into "x（'report' の既定
    // 2 を 超えたときだけ）。数は count、名前は pattern（無名なら空）。
    lines_yanked,
    // 本文の行を全部消した（Vim の no_lines_msg）。--No lines in buffer--
    no_lines_in_buffer,
    // `:g` が当たる行を見つけなかった（Vim の ex_global の smsg・エラーではない）。
    // Pattern not found: <pattern>
    global_not_found,
    // `:v` `:g!` の全部の行が当たった（同じくエラーではない）。Pattern found in every line:
    // <pattern>
    global_every_line,
    // `:g` の中で Nib がまだ流せない形（行ごとに広がる `~` の置き換え・ADR 0168 の段 3a）。
    // Not supported（ExFailure::unsupported_argument と同じ言葉）
    not_supported,
    // `:m` の行き先が動かす範囲の中（#2193 の段 1）。E134: Cannot move a range of lines into itself
    move_into_itself,
    // `:pu` の読むレジスタが空（#2193 の段 1）。E353: Nothing in register x（pattern は名前）
    nothing_in_register,
    // `:m` が 3 行以上を動かした（Vim の do_move の smsg・'report' の既定 2）。N lines moved
    lines_moved,
    // `:t` `:pu` と `:g` が 3 行以上を足した（Vim の msgmore）。N more lines
    more_lines,
    // `:>` `:<` が 3 行以上を動かした（Vim の op_shift の報せ）。N lines >ed M time(s)（pattern は
    // `>` か `<`・lines は段の数）
    lines_shifted,
    // `:sort` の旗とパターンの字面の誤り（#2435・Vim の E475 E474 E654・Vim は読む前に u_save する
    // ので engine が saved_only の単位と一緒に出す）。E474: Invalid argument
    invalid_argument
};
} // namespace nenenib::core
