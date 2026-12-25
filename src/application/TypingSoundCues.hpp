#pragma once

namespace nenenib::application
{
// 次に出す frame の後で鳴らす合図（ADR 0211 の決定 4）。種類ごとに真偽 1 つなので、1 枚の frame に
// 畳まれた打鍵は種類ごとに 1 回だけ鳴る。
struct TypingSoundCues
{
    bool key = false;
    bool erase = false;
    bool line_break = false;
};
} // namespace nenenib::application
