#pragma once

#include <cstdint>

namespace nenenib::application
{
// 操作を頼んだ所。list は F1 の一覧から選んだ、key はキーを押した。
enum class OperationOrigin : std::uint8_t
{
    list,
    key
};
} // namespace nenenib::application
