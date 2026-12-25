#pragma once

#include "ExFailure.hpp"
#include "ExSubstituteRequest.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// 範囲の後ろの命令が `:s` の族（`:s` `:su[bstitute]` `:sg` `:si` … `:&` `:&&` `:~`）なら、その字面
// （ADR 0168 の決定 1〜3・Vim の find_ex_command と ex_substitute の読み）。ほかの命令は値なし。
// 範囲は呼ぶ側が置く。字面の失敗は区切りが英字（E146）・回数が 0（E939）・後ろに余り（E488）で、
// まだ受けない形（`p` `#` `l` のフラグ・`\=` の式・`\/` `\?` `\&` の区切り・ASCII の外の
// 区切り）は unsupported_argument。`c` は段 2a で受ける（ADR 0168 の決定 6）。
[[nodiscard]] std::optional<std::expected<ExSubstituteRequest, ExFailure>>
substitute_command(std::string_view text);

// 区切り delimiter までのパターンの長さ（Vim の skip_regexp_ex の部分集合）。`\` の次と `[...]` の
// 中の区切りは終わりにしない。区切りが無ければ text の長さ。`:s` と `:g` が同じ 1 本で読む
// （ADR 0168 の段 3a）。
[[nodiscard]] std::size_t ex_pattern_end(std::string_view text, char delimiter) noexcept;

// 閉じる `]` の無い最初の `[` の位置（Vim ではここから後ろに区切りは無い・#2469）。無ければ pattern
// の 長さ。
[[nodiscard]] std::size_t ex_unclosed_collection(std::string_view pattern) noexcept;
} // namespace nenenib::core
