#pragma once

#include "OutsideChange.hpp"
#include "OutsideQuestion.hpp"
#include "SaveAnswer.hpp"
#include "SaveDocument.hpp"
#include "SaveGuard.hpp"
#include "SaveQuestion.hpp"

#include <utility>

namespace nenenib::ui::win32
{
// 外の変更の問い（ADR 0202 の決定 6）の答えの後の一歩。ui は一歩に従って意図を送るだけ。
enum class OutsideStep
{
    // 確かめを飛ばして書く（SaveDocument の guard を overwrite
    // に・消えたファイルは元の場所に作り直す）。
    overwrite,
    // 名前を付けて保存の箱へ（外の版はそのまま残る）。
    save_elsewhere,
    // 外の版を読み直す（ReloadDocument・undo の 1 歩で自分の変更に戻せる）。
    reload,
    // 何もしない（未保存のまま）。
    stay,
};

// 答え → 一歩（SaveStep.hpp の save_step の隣の純関数）。discard はこの問いでは出ないので stay、
// cancel は「キャンセルを押した」と「箱を出せなかった・知らない id」の両方で stay。読み直すは
// 読み直すのボタンを持つ形（changed_outside と
// created_outside）でだけ一歩になる（閉じる確認の中の形は持たない）。
[[nodiscard]] constexpr OutsideStep outside_step(SaveQuestion question, SaveAnswer answer) noexcept
{
    switch (answer)
    {
    case SaveAnswer::save:
        return OutsideStep::overwrite;
    case SaveAnswer::save_elsewhere:
        return OutsideStep::save_elsewhere;
    case SaveAnswer::reload:
        return question == SaveQuestion::changed_outside ||
                       question == SaveQuestion::created_outside
                   ? OutsideStep::reload
                   : OutsideStep::stay;
    case SaveAnswer::discard:
    case SaveAnswer::cancel:
        return OutsideStep::stay;
    }
    std::unreachable();
}

// どの形で聞くか（#2166 のレビュー m4）。消えたファイルは missing_outside、閉じる確認の中から入った
// 保存は読み直すを除いた形（読み直した本文が保存済みになって確認が通り、自分の変更が消える事故を
// 避ける・決定 6）。
[[nodiscard]] constexpr SaveQuestion outside_question_shown(application::OutsideChange change,
                                                            bool closing) noexcept
{
    switch (change)
    {
    case application::OutsideChange::missing:
        return SaveQuestion::missing_outside;
    case application::OutsideChange::created:
        return closing ? SaveQuestion::created_outside_closing : SaveQuestion::created_outside;
    case application::OutsideChange::changed:
        return closing ? SaveQuestion::changed_outside_closing : SaveQuestion::changed_outside;
    }
    std::unreachable();
}

// 答え「上書きして保存」が送り直す意図: 止めた保存を、確かめを飛ばす印と立てた文書を添えて
// （#2166 のレビュー m1）。
[[nodiscard]] inline application::SaveDocument
outside_overwrite(const application::OutsideQuestion &question)
{
    application::SaveDocument again = question.save;
    again.guard = application::SaveGuard::overwrite;
    again.answering = question.document;
    return again;
}
} // namespace nenenib::ui::win32
