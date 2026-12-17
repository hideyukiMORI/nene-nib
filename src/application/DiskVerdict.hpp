#pragma once

#include <cstdint>

namespace nenenib::application
{
// 裏で読んだ印の答えから決める次の一歩（ADR 0202 の決定 4 の手順 1〜3・disk_verdict の値）。
// - unchanged: 何もしない（印が同じ・読めない（分からない））。
// - missing: ファイルが無い（missing にする。前が missing でなければ 1 行）。
// - returned: missing だったファイルが戻った（1 行。中身は compare と同じく比べる）。
// - compare: 印が違う。中身を比べる（アクティブなら裏で読み、脇のタブなら unverified を置く）。
// - diverged: 印が違い、比べられない大きさ（64 MiB を超える）。読まずに違うと見る。
enum class DiskVerdict : std::uint8_t
{
    unchanged,
    missing,
    returned,
    compare,
    diverged
};
} // namespace nenenib::application
