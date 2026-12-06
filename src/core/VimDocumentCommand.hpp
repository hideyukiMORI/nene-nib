#pragma once

#include "ExDocumentVerb.hpp"

namespace nenenib::core
{
// `ZZ` `ZQ` が保存と終了の Ex を頼む（#2190・Vim の nv_Zet は do_cmdline_cmd で `:x` と `:q!` を
// 流す）。engine はタブも未保存も知らないので、この値を返すだけで、流すのは controller が Ex と同じ
// 1 本（run_document_request）で行う（VimDiagnosticCommand と同じ形）。状態と失敗の印は表に行が
// 無かったときと同じまま。公開 aggregate（CPP-003）。
struct VimDocumentCommand
{
    ExDocumentVerb verb;
};
} // namespace nenenib::core
