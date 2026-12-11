#pragma once

#include "AutosaveId.hpp"
#include "EditMode.hpp"
#include "SnippetField.hpp"

#include <cstddef>
#include <vector>

namespace nenenib::application
{
// 穴埋めの途中の状態（ADR 0200 の 2026-12-11 の追補・#2258）。窓に 1 つで、アクティブな文書の物。
// 持つのは controller（補完の面と同じ形・EditorState には置かない）。
// - document は穴埋めを始めた文書の退避番号、mode は始めたときのモード（変わったら終わる）。
// - fields は場所の列（回る順・最後は最後の場所 0）、current は今の場所の位置。
// - untouched は今の場所が「まだ触っていない場所」（Tab で来た既定の字のある場所で、まだ編集が
//   無い）であること。Vim の INSERT では選択の面の色で描き、最初に打った字がその範囲を置き換える。
// 言語サーバーの補完の確定（insert_lsp_snippet・Vim は engine の確定の後の begin_snippet）と、
// 本文の字と範囲を渡す入口（insert_snippet・自分で登録するスニペット #2182 と Emmet の跳び先が
// 載る）の両方がここに置く。公開 aggregate（CPP-003）。
struct SnippetSession
{
    AutosaveId document;
    core::EditMode mode;
    std::vector<core::SnippetField> fields;
    std::size_t current = 0;
    bool untouched = false;
};
} // namespace nenenib::application
