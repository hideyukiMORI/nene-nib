#pragma once

#include "FileStampTarget.hpp"

#include <cstdint>
#include <vector>

namespace nenenib::application
{
// 裏で印を読む要求（ADR 0202 の決定 2・ADR 0004 の不変の要求値）。ticket は application が進める
// 通し番号で、届いた答えがどの要求のものかを見分ける。公開 aggregate（CPP-003）。
struct FileStampRequest
{
    std::uint64_t ticket;
    std::vector<FileStampTarget> targets;
};
} // namespace nenenib::application
