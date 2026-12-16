#pragma once

#include "ExViewVerb.hpp"

namespace nenenib::core
{
// `Ctrl-G` と `ga` が 1 行の知らせを頼む（#2193 の段 2・Vim の nv_ctrlg の fileinfo と nv_g_cmd の
// do_ascii）。engine は文書の名前も未保存も知らないので、この値を返すだけで、知らせを作るのは
// controller が Ex の `:f` `:as` と同じ 1 本（run_view_request）で行う（VimDocumentCommand と
// 同じ形）。本文・キャレット・undo の単位・`.` の記録は動かさない。公開 aggregate（CPP-003）。
struct VimViewCommand
{
    ExViewVerb verb;
};
} // namespace nenenib::core
