#pragma once

#include "AutosaveId.hpp"
#include "FileStamp.hpp"

#include <cstdint>

namespace nenenib::application
{
// 外の変更を比べるために裏で頼んだ読み（ADR 0202 の決定 4・controller の outside_reads_ の 1 行）。
// asked は頼んだ時点に文書が覚えていた印で、答えが届いた時点で文書の印がこれと違えば（間に自分の
// 保存が通った）答えを捨てる。公開 aggregate（CPP-003）。
struct OutsideRead
{
    AutosaveId tab;
    std::uint64_t ticket;
    FileStamp asked;
};
} // namespace nenenib::application
