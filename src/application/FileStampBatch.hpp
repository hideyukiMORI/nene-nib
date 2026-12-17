#pragma once

#include "AutosaveId.hpp"
#include "FileFailure.hpp"
#include "FileStamp.hpp"

#include <cstdint>
#include <expected>
#include <utility>
#include <vector>

namespace nenenib::application
{
// 1 つのタブの印の答え（ADR 0202 の決定 2）。無い（not_found）は
// missing、ほかの失敗は「分からない」。
using FileStampAnswer = std::pair<AutosaveId, std::expected<FileStamp, FileFailure>>;

// 裏で読んだ印の答え（決定 2）。要求の ticket と、頼んだタブごとの答え。公開 aggregate（CPP-003）。
struct FileStampBatch
{
    std::uint64_t ticket;
    std::vector<FileStampAnswer> stamps;
};
} // namespace nenenib::application
