#pragma once

#include "AutosaveId.hpp"

#include <optional>

namespace nenenib::application
{
// アクティブな文書をファイルから読み直す（ADR 0202 の決定 5）。来る道は `:e!`・F1 の操作
// 「読み直す」・保存の問いの答え「外の版を読み直す」。読み直しは本文の変わった所だけを置き換える
// 1 回の編集で、undo の 1 歩で戻せる。未保存の変更を捨てるかは ui が先に聞く（`:e!` と操作）。
// answering は問いの答えとして送るときの、問いを立てた文書（アクティブがそれと違えば何もしない・
// #2166 のレビュー m1）。単独で妥当な値なので公開 aggregate（CPP-003）。
struct ReloadDocument
{
    std::optional<AutosaveId> answering = std::nullopt;
};
} // namespace nenenib::application
