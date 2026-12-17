#pragma once

#include <cstdint>

namespace nenenib::core
{
// ステータスバーの測った文の幅（物理画素・描画と同じ書式で ui が測る・#1658・#2356）。mode は
// モードの文、position は行と桁の文。どちらも単独で妥当な公開 aggregate。
struct StatusTextWidths
{
    std::int32_t mode;
    std::int32_t position;
};
} // namespace nenenib::core
