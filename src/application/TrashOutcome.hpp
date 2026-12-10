#pragma once

#include "FileEntryFailure.hpp"
#include "FilePath.hpp"

#include <cstdint>
#include <expected>

namespace nenenib::application
{
// ごみ箱へ送った結果（ADR 0204 の決定 5）。ticket と path は頼みのまま、result は送れたか失敗の
// 理由。公開 aggregate（CPP-003）。
struct TrashOutcome
{
    std::uint64_t ticket;
    core::FilePath path;
    std::expected<void, FileEntryFailure> result;
};
} // namespace nenenib::application
