#pragma once

#include "ExplorerAction.hpp"

namespace nenenib::application
{
// F1 の一覧（と木のメニュー）から選んだエクスプローラーのファイル操作（#1014・ADR 0204 の決定 4）。
// 面の鍵の ExplorerKey と同じ begin_explorer_action へ行く。使う人の操作。
struct RunExplorerAction
{
    ExplorerAction action;
};
} // namespace nenenib::application
