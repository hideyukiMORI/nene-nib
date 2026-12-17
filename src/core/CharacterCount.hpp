#pragma once

#include "TextBuffer.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// Zen の字数を数える本文の上限（1 MiB・ADR 0208 の決定 7）。これを超える本文では字数を出さない。
inline constexpr std::size_t character_count_limit_bytes = std::size_t{1024} * 1024;

// 改行（LF と CR）を除いたコードポイントの数。UTF-8 の続きのバイトでないバイトを数える（SIMD の
// 数え方は src/core/simd/ に無いので、組み込み関数を使わない 1 本）。
[[nodiscard]] std::size_t character_count(std::string_view text) noexcept;

// 本文全体の字数。本文が character_count_limit_bytes を超えれば値なし。piece の借用を順に数え、
// 本文を写さない。
[[nodiscard]] std::optional<std::size_t> document_character_count(const TextBuffer &text);
} // namespace nenenib::core
