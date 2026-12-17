#pragma once

#include <cstdint>

namespace nenenib::application
{
// 読みをどのスレッドで揃えるか（ADR 0202 の決定 4）。caller_when_small は開く道の今の振る舞い
// （小さなファイルは呼んだスレッドで揃え、大きなファイルだけ裏へ回す・ADR 0159 の決定 3）。worker
// は 外の変更の確かめと読み直しの読みで、小さなファイルも裏で読む（窓のスレッドを待たせない）。
enum class DocumentReadThread : std::uint8_t
{
    caller_when_small,
    worker
};
} // namespace nenenib::application
