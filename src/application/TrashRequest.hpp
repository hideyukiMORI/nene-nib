#pragma once

#include "FilePath.hpp"

#include <cstdint>

namespace nenenib::application
{
// ごみ箱へ送る頼み（ADR 0204 の決定 5）。path は送るファイルかフォルダ、ticket は application が
// 進める券で、届いた結果がどの頼みのものかを見分ける。公開 aggregate（CPP-003）。
struct TrashRequest
{
    core::FilePath path;
    std::uint64_t ticket;
};
} // namespace nenenib::application
