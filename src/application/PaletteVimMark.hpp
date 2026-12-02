#pragma once

#include "PreviewAnchor.hpp"
#include "TextPosition.hpp"

namespace nenenib::application
{
// Ctrl+P のマークの候補 1 つが指す所（#1932・ADR 0197 の決定 2）。面を開くときに controller が今の
// 文書のマークから控え、候補の command はこの列の位置（診断の候補 PaletteDiagnostic と同じ形）。
// at はマークの行と桁（選ぶとここへ跳ぶ）、anchor はプレビュー欄の窓の中心とマークの桁の 1 字
// （決定 3）、name はマークの字（一覧の上の Ctrl+D で消す字・決定 4）。公開 aggregate（CPP-003）。
struct PaletteVimMark
{
    core::TextPosition at;
    PreviewAnchor anchor;
    char name;
};
} // namespace nenenib::application
