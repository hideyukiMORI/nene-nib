#pragma once

#include <cstdint>

namespace nenenib::core
{
// `.nibrc` の 1 行の問題の種類（ADR 0206 の決定 6・#2326）。文は nibrc_problem_text が `ui_text`
// の行から作る。overridden・inert_option・reserved_option・fixed_option
// が警告で、ほかは誤り（重さは nibrc_problem_severity の 1 か所）。
enum class NibrcProblemKind : std::uint8_t
{
    // ファイルが nibrc_byte_limit を超える（全体を読まない）。
    too_large,
    // 行の頭の `#`（コメントは `"`）。
    hash_comment,
    // 1 行が `:` の入力行の上限を超える。
    line_too_long,
    // UTF-8 で読めない字か制御文字。
    invalid_text,
    // `:set` の知らない名前（name に打った名前・candidate に近い名前）。
    unknown_option,
    // `:set` の名前は在るが、値か書き方が受けられない（name に打った引数）。
    invalid_value,
    // `:colorscheme` の知らない配色（name・candidate）。
    unknown_theme,
    // map の知らない鍵の名前（name・candidate）。
    unknown_key,
    // map の左辺が長すぎる（limit に上限の打鍵の数）。
    long_lhs,
    // `mapleader` が 1 つの鍵でない。
    bad_leader,
    // map の左辺か右辺が無い。
    empty_keys,
    // 設定の行に書けない割り当て。
    unwritable_mapping,
    // 外す割り当てが無い（name に左辺）。
    no_such_mapping,
    // 文書ごとの値（name に option の名前）。
    document_value,
    // 値を置かない行（問い・一覧）。
    question,
    // `:syntax`（色分けは常にオン）。
    syntax_command,
    // 今の値から動かす書き方（数の `+=` `-=` `^=`・真偽の `!` `inv`・name に引数）。起動のたびに
    // 値が変わるので誤り（決定 A）。
    moving_value,
    // `.nibrc` に書けない命令。
    command,
    // 範囲つきの行。
    range,
    // ほかの Ex の失敗（name に `:` の行と同じ Vim の形の英語の知らせ）。
    ex_failure,
    // 同じ値を前の行でも決めている（警告・name に名前・line に前の行）。
    overridden,
    // Nib では効き目の無い option（警告・name に長い名前・#2336・ADR 0207）。行は通す。
    inert_option,
    // まだ対応していない option（警告・name に長い名前・#2336）。行は通す。
    reserved_option,
    // Nib が断る option（name に打った引数・#2336）。
    refused_option,
    // Nib の値が 1 つに決まっていて変えられない option に違う値を置いた（警告・name に長い名前・
    // value に Nib の値・#2336 の追補）。行は通す（vimrc の定番の行で保存を止めない・D143）。
    fixed_option,
    // 窓の記憶の値で、`.nibrc` では効かない option（'restorewindow'・name に長い名前・#2373）。
    // 起動では window.v1 を書かないので写さず、黙って捨てずに誤りとして数える（ADR 0206 の
    // 2026-12-18 の追補 4）。
    window_value
};
} // namespace nenenib::core
