#pragma once

#include "AutosaveId.hpp"
#include "OutsideChange.hpp"
#include "SaveDocument.hpp"
#include "SaveEveryTab.hpp"

#include <optional>

namespace nenenib::application
{
// 保存の前の確かめが立てる問い（ADR 0202 の決定 6）。保存は書かずに止まり、ui が ask_save で
// 聞いて答えの一歩を送る。document は問いを立てた文書（タブの退避番号）、save は止めた保存の意図
// で、ui は答えの意図に document を添え（answering）、上書きは save を確かめを飛ばす印つきで
// 送り直す。答えが届いたときにアクティブな文書が document と違えば controller は何もしない
// （#2166 のレビュー m1）。どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct OutsideQuestion
{
    OutsideChange change;
    AutosaveId document;
    SaveDocument save;
    // すべてのタブを書く道（#2202）で見ているタブに立てた問いなら、その続き。ui は答えが取消で
    // なければ、答えの意図の後にこれを送る（取消なら残りも書かない）。
    std::optional<SaveEveryTab> rest = std::nullopt;
};
} // namespace nenenib::application
