#pragma once

#include <cstddef>

namespace nenenib::core
{
// 自分で登録するスニペットの上限（ADR 0205 の決定 4）。越えた分は読まず、1 行の知らせにする。
// 1 ファイルの大きさ・フォルダの中で読むファイルの数・面の候補の数（prefix ごとに 1 つ・全部の
// ファイルの和）・1 つの本文の大きさ。候補 1 つが面へ写す字にも上限を置く（prefix・補足・下見の
// 字）。長すぎる prefix は落とし、補足と下見は切る。面を開くときの確保は「候補の数 × 1 つの候補の
// 字の上限」で抑えられ、本文は面へ写さない（#2264 のレビュー M1）。
inline constexpr std::size_t user_snippet_file_bytes = std::size_t{1} << 20U;
inline constexpr std::size_t user_snippet_file_limit = 64;
inline constexpr std::size_t user_snippet_limit = 2048;
inline constexpr std::size_t user_snippet_body_bytes = std::size_t{64} << 10U;
inline constexpr std::size_t user_snippet_prefix_bytes = 128;
inline constexpr std::size_t user_snippet_detail_bytes = 256;
inline constexpr std::size_t user_snippet_preview_bytes = 64;
} // namespace nenenib::core
