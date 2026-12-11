#pragma once

#include <cstddef>

namespace nenenib::core
{
// 自分で登録するスニペットの上限（ADR 0205 の決定 4）。越えた分は読まず、1 行の知らせにする。
// 1 ファイルの大きさ・フォルダの中で読むファイルの数・スニペットの数・1 つの本文の大きさ。
inline constexpr std::size_t user_snippet_file_bytes = std::size_t{1} << 20U;
inline constexpr std::size_t user_snippet_file_limit = 64;
inline constexpr std::size_t user_snippet_limit = 2048;
inline constexpr std::size_t user_snippet_body_bytes = std::size_t{64} << 10U;
} // namespace nenenib::core
