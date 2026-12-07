#pragma once

#include <cstdint>

namespace nenenib::application
{
// ファイルの印（ADR 0202 の決定 1）。大きさと更新の時刻（ftLastWriteTime の 64 bit
// の生の値）の組で、 等しいかだけで比べる（大小・差・経過・今の時刻とは比べない。OS
// の属性を等しいかで見るのは ARC-007 の「現在時刻」ではない・ADR 0137 の追補 #1634 の決定
// 2）。印は「確かめるきっかけ」で、変わったか の判定は中身で行う。公開 aggregate（CPP-003）。
struct FileStamp
{
    std::uint64_t size;
    std::uint64_t written;
};

// 比べは非メンバーの == だけ（CPP-003）。
[[nodiscard]] constexpr bool operator==(const FileStamp &left, const FileStamp &right) noexcept
{
    return left.size == right.size && left.written == right.written;
}
} // namespace nenenib::application
