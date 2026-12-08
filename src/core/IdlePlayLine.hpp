#pragma once

#include "IdlePoint.hpp"

#include <string_view>

namespace nenenib::core
{
// 演出が使う 1 行（ADR 0203 の決定
// 4）。起動画面にいま出ている題と一覧の名前（場所の欄は入れない）。 home
// は起動画面でその行が在る位置（升の固定小数）。text は呼び手が持つ文字列を借りる。公開
// aggregate（CPP-003）。
struct IdlePlayLine
{
    std::string_view text;
    IdlePoint home;
};
} // namespace nenenib::core
