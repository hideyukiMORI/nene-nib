#pragma once

#include "VimKeysChoice.hpp"

namespace nenenib::application
{
// 問いの面の焦点（Enter で押されるボタン）を移す（ADR 0210 の決定 5）。使う人の操作で、
// keeps_tab_walk にも begin_intent の表にも書かない。
struct FocusVimKeysAnswer
{
    core::VimKeysChoice answer;
};
} // namespace nenenib::application
