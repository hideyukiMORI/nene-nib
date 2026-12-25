#pragma once

#include "VimKeysChoice.hpp"

namespace nenenib::application
{
// 問いの面のボタンを押した（ADR 0210 の決定 5）。answer を効かせて覚え、面を閉じる。使う人の操作
// なので keeps_tab_walk にも begin_intent の表にも書かない（歩きは面を開いた切り替えで終わって
// いる）。面が開いていなければ何もしない。
struct AnswerVimKeys
{
    core::VimKeysChoice answer;
};
} // namespace nenenib::application
