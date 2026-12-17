#pragma once

#include "AutosaveId.hpp"
#include "FileStamp.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace nenenib::application
{
// 裏で頼んだ印の確かめ（ADR 0202 の決定 3・controller の outside_check_）。asked はタブごとの頼んだ
// 時点に文書が覚えていた印で、答えが届いた時点で文書の印がこれと違うタブ（間に自分の保存が通った）の
// 答えは捨てる。新しい確かめを頼むと前の確かめの答えは使わない。公開 aggregate（CPP-003）。
struct OutsideCheck
{
    std::uint64_t ticket;
    std::vector<std::pair<AutosaveId, FileStamp>> asked;
};
} // namespace nenenib::application
