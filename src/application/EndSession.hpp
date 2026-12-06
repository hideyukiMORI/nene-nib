#pragma once

#include "SessionEnd.hpp"
#include "WindowPlacement.hpp"

#include <optional>

namespace nenenib::application
{
// 窓を壊す直前に ui が送る意図（ADR 0059 の決定 3）。controller は状態から前回のタブの一覧を作って
// SessionPort::write へ渡す。文書もタブも変えず、書けなくても何も出さない。
// unsaved_discarded は、使う人が「保存しますか」に「いいえ」と答えて未保存を捨てて閉じたこと
// （ADR 0137 の決定 5）。確かめずに閉じる OS の終了（WM_ENDSESSION）では偽のまま。
// placement は閉じていく窓の通常時の位置と大きさ（ADR 0199 の決定 7）。ui が窓を隠す前に読んで
// 添え、controller が「覚える」なら window.v1 へ書く。読めなければ空（記録を書き換えない）。
struct EndSession
{
    SessionEnd reason;
    bool unsaved_discarded = false;
    std::optional<core::WindowPlacement> placement = std::nullopt;
};
} // namespace nenenib::application
