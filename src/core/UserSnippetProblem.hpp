#pragma once

#include <cstdint>

namespace nenenib::core
{
// スニペットのファイルを読んだときの断りの閉じた一覧（ADR 0205 の決定 4・5）。期待される失敗なので
// 例外にしない（CPP-005）。どれもそのファイル（か越えた分）だけを飛ばし、ほかのファイルと設定には
// 触れない。
enum class UserSnippetProblem : std::uint8_t
{
    // 開けない・読めない（拒否・共有違反・ディスクのファイルでない）
    unreadable,
    // 1 ファイルの上限（user_snippet_file_bytes）を越えた
    too_large,
    // JSONC として読めない（JSON の文法の誤り・正しい UTF-8 でない・入れ子が深すぎる）
    not_json,
    // 一番外が object でない
    not_object,
    // 形の違う項目（prefix か body が無い・型が違う・本文が上限を越えた）を count 個飛ばした
    skipped_items,
    // ファイルの数の上限（user_snippet_file_limit）を越えた。file から後のファイルは読まない
    too_many_files,
    // スニペットの数の上限（user_snippet_limit）を越えた。file の途中から後は読まない
    too_many_snippets
};
} // namespace nenenib::core
