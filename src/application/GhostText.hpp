#pragma once

#include "LineNumber.hpp"

#include <string>

namespace nenenib::application
{
// ゴーストテキストの表示値（ADR 0200 の決定 2・#2137）。補完の面で Tab を押すと入る字のうち、まだ
// 打っていない残り（最初の行だけ）を、操作中の枠（frame の lines の枠）のキャレットの行の行末に
// 薄く描く。line はキャレットの行、text は残りの字（空でない）。本文・履歴・保存・録画・`.`・
// レジスタ・undo には触れない。公開 aggregate（CPP-003）。
struct GhostText
{
    core::LineNumber line;
    std::string text;
};
} // namespace nenenib::application
