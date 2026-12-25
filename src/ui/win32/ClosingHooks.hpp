#pragma once

#include "SaveAnswer.hpp"
#include "SaveQuestion.hpp"

#include <functional>

namespace nenenib::ui::win32
{
// 閉じる確認（ClosingConfirm.hpp）が見ているタブについて読む・頼む口。EditorWindow
// が自分の道を渡し、
// 試験は替え玉を渡して、どの問いをどの順で出すかを縛る。どの欄も単独で妥当なので公開 aggregate。
struct ClosingHooks
{
    // 未保存が無い。
    std::function<bool()> saved;
    // 誤りが残った `.nibrc` なので保存を断られる（EditorController::nibrc_save_refused）。
    std::function<bool()> save_refused;
    // 自動退避に残せたか（EditorController::keep_active_draft・描画の喪失だけ）。
    std::function<bool()> keep_draft;
    std::function<SaveAnswer(SaveQuestion)> ask;
    std::function<void()> save;
    std::function<void()> save_elsewhere;
};
} // namespace nenenib::ui::win32
