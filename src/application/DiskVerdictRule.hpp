#pragma once

#include "DiskState.hpp"
#include "DiskVerdict.hpp"
#include "FileFailure.hpp"
#include "FileStamp.hpp"

#include <expected>

namespace nenenib::application
{
// 裏で読んだ印の答え seen を、覚えた印 remembered と今の外の様子 disk に照らして次の一歩を決める
// （ADR 0202 の決定 4・純関数の 1 本）。controller は値に従うだけで、印を自分で比べない。
[[nodiscard]] DiskVerdict disk_verdict(const std::expected<FileStamp, FileFailure> &seen,
                                       FileStamp remembered, DiskState disk) noexcept;
} // namespace nenenib::application
