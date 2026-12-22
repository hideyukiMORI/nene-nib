#pragma once

#include "ExSortKey.hpp"

#include <optional>
#include <string>

namespace nenenib::core
{
// `:[range]sor[t][!] [b][f][i][n][o][r][u][x] [/{pattern}/]` の旗とパターン（#2435・Vim の
// ex_sort の字面）。逆順の `!` は ExLinesRequest の bang。key は鍵の種類、ignore_case は `i`、
// unique は `u`（並べた後で前の行と同じ行を落とす・比べるのは行の全体）、on_match は `r`
// （パターンに当たった所そのもので比べる・無ければ当たりの後ろ）。pattern は区切りの間の字面
// （空ならその時の直前の検索）で、delimiter はその区切り。invalid
// は字面の誤り。どの値も単独で妥当なので公開 aggregate（CPP-003）。
struct ExSortOptions
{
    ExSortKey key = ExSortKey::text;
    bool ignore_case = false;
    bool unique = false;
    bool on_match = false;
    std::optional<std::string> pattern = std::nullopt;
    char delimiter = '/';
    // 旗とパターンの字面の誤り（旗の外の英字・2 つ目のパターン・閉じないパターン・数の種類の 2 つ
    // 以上）。Vim は範囲が 2 行以上なら読む前に u_save するので、断るのは engine（saved_only
    // の単位）。
    bool invalid = false;
};
} // namespace nenenib::core
