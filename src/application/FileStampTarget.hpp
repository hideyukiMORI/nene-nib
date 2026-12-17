#pragma once

#include "AutosaveId.hpp"
#include "FilePath.hpp"

#include <utility>

namespace nenenib::application
{
// 裏で印を読むタブの 1 つ（ADR 0202 の決定 2）。タブはパス・帯の位置・題名ではなく退避番号で
// 名指しする（CLAUDE.md の自動退避の節）。組なので std::pair の別名（CPP-011）。
using FileStampTarget = std::pair<AutosaveId, core::FilePath>;
} // namespace nenenib::application
