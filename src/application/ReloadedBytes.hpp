#pragma once

namespace nenenib::application
{
// 読み直しの編集（ADR 0202 の決定 5 と 2026-12-07 の追補 2）。replace は範囲と字を読んだ本文の
// バイトの通りに当て、Vim の eol の旗の文書の最後の改行の足し引き（vim_end_of_line_kept）を
// 通さない。マークとほかの枠は行の規則 shifted と同じく 1 つの編集で直す。中身の無い印
// （CPP-003）。
struct ReloadedBytes
{
};
} // namespace nenenib::application
