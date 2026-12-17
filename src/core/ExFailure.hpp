#pragma once

#include "DisplayText.hpp"

#include <cstdint>

namespace nenenib::core
{
enum class ExFailure : std::uint8_t
{
    unknown_command,
    unknown_option,
    unknown_theme,
    invalid_font_size,
    invalid_font_family,
    invalid_text,
    too_long,
    // Vim が受ける形のうち Nib がまだ受けない引数（ADR 0057 の決定 4・`:tabnext +1` など）。
    // 文言は Vim の E 番号ではなく Nib の言葉で、入力を添えるのは ex_failure_message の 2 引数版。
    unsupported_argument,
    // option の値が閉じた選択肢に無い（`:set filetype=<名前>` の名前が Nib の言語に無い・
    // ADR 0154 の決定 4）。文言は Vim の E474: Invalid argument。
    invalid_argument,
    // 範囲を取らない命令に範囲が付いた（VISUAL の `:'<,'>set` や回数の `:.,.+2noh`・ADR 0022 の
    // 追補 #1526）。文言は Vim の E481: No range allowed。
    no_range_allowed,
    // `:s` の区切りが英字（ADR 0168 の決定 1）。文言は Vim の E146。
    letter_delimiter,
    // `:s` の回数が INT_MAX 以上（ADR 0168 の追補 14）。文言は Vim の E1510: Value too large。
    value_too_large,
    // `:s` のフラグと回数の後ろの余り（ADR 0168 の決定 2）。`:d` `:y` のレジスタと回数の後ろの
    // 余りも同じ（段 3a）。文言は Vim の E488。
    trailing_characters,
    // `!` を取らない命令の `!`（`:d!` `:y!` `:v!`・ADR 0168 の段 3a）。文言は Vim の E477。
    no_bang_allowed,
    // パターンの無い `:g`（ADR 0168 の段 3a）。文言は Vim の E148。
    global_pattern_missing,
    // 引数の要る命令に引数が無い（`:delmarks`・#1932・ADR 0197 の決定 5）。文言は Vim の E471。
    argument_required,
    // 'whichwrap' の値に置けない字（`:set whichwrap=b,z`・#2213）。文言は Vim の E539。
    illegal_character,
    // Vim に在るが Nib が断る option（捨てると本文の読み方か保存の形が Vim と変わる・#2336・ADR
    // 0207 の決定 1）。文言は理由つきの Nib の言葉で、入力を添えるのは ex_failure_message の 2
    // 引数版。
    refused_option,
    // 負の値を受けない数の option に負の値（`:set tw=-1`・#2336）。文言は Vim の E487。
    not_positive,
    // `:k` `:mark` の名前がマークにならない字（`:mark ;`・#2320）。文言は Vim の E191。
    mark_name_invalid
};

[[nodiscard]] DisplayText ex_failure_message(ExFailure failure);
} // namespace nenenib::core
