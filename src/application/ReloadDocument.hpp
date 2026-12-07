#pragma once

namespace nenenib::application
{
// アクティブな文書をファイルから読み直す（ADR 0202 の決定 5）。来る道は `:e!`・F1 の操作
// 「読み直す」・保存の問いの答え「外の版を読み直す」。読み直しは本文の変わった所だけを置き換える
// 1 回の編集で、undo の 1 歩で戻せる。未保存の変更を捨てるかは ui が先に聞く（`:e!` と操作）。
// 中身の無い意図（CPP-003）。
struct ReloadDocument
{
};
} // namespace nenenib::application
