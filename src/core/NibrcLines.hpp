#pragma once

#include "NibrcLine.hpp"
#include "NibrcText.hpp"

#include <string_view>

namespace nenenib::core
{
// `.nibrc` を行に分ける 1 本（ADR 0206 の決定 4・#2326）。先頭の UTF-8 BOM を読み飛ばし、改行は
// LF・CRLF とその混ざりを読む（CR だけの改行は行の中の字として残し、Ex の評価が制御文字として
// 断る）。行の頭の空白（空白と Tab）と `:` を落とした中身で種類を決める。
[[nodiscard]] NibrcText nibrc_lines(std::string_view bytes);

// 行の中身（行の頭の空白と `:` を落とした所から改行の前まで）。Ex の評価に渡す字。
[[nodiscard]] std::string_view nibrc_command(std::string_view bytes,
                                             const NibrcLine &line) noexcept;
} // namespace nenenib::core
