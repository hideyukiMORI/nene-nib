#pragma once

#include "FilePath.hpp"

#include <string>

namespace nenenib::application
{
// ごみ箱へ送る前の y / n の問い（#1014・ADR 0204 の決定 9）。CommandInput の 1 値で、`:s///c` の
// 問い（SubstituteQuestion）と同じく、開いている間は文字を答え（y n）としてだけ読む。path は問いを
// 開いたときの行の経路（裏で行がずれても取り違えない）、shown は画面の言語で組んだ問いの文。値は
// 単独で妥当な公開 aggregate（CPP-003）。欄の順は shown が先（`remember({経路})` の波括弧が
// この型にも当たって曖昧にならないように）。
struct TrashQuestion
{
    std::string shown;
    core::FilePath path;
};
} // namespace nenenib::application
