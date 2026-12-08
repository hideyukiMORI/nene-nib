#pragma once

#include "IdlePoint.hpp"

#include <cstdint>

namespace nenenib::core
{
// 演出のペン先（ADR 0203 の決定 4）。at は先端の位置、heading は先端の向き（長さ 256 の単位
// ベクトル・y は下が正）、opacity は 0〜255（飛んで来るときと去るときに薄い）。形は IdleNibShape の
// 表、大きさは idle_nib_height_percent、色は text。公開 aggregate（CPP-003）。
struct IdleNib
{
    IdlePoint at;
    IdlePoint heading{0, 256};
    std::uint8_t opacity = 0;
};
} // namespace nenenib::core
