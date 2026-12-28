#pragma once

#include <cstdint>
#include <utility>

namespace nenenib::application
{
// 開いている文書とディスクの様子（ADR 0202 の決定 1）。段 1 で立てるのは agreed と missing だけ
// （unverified と diverged は窓が前に戻ったときの確かめ・段 2）。
enum class DiskState : std::uint8_t
{
    // 覚えた印とディスクが合う（か、確かめていない）。
    agreed,
    // 印が違った。中身はまだ比べていない（段 2）。
    unverified,
    // 中身が保存時点と違い、未保存の変更があるので読み直さなかった（段 2）。保存の時に聞く。
    diverged,
    // 保存の直前にファイルが無かった。保存の時に聞く（決定 6）。
    missing,
    // 名前は決まったが、まだ 1 度も書いていない（ADR 0056 の 2026-12-28 の追補・#2251）。印は無い。
    // 最初の保存で agreed になる。
    unwritten
};

// 覚えている限りディスクに無いか。次の保存でファイルが新しく出来る（D137 の木の読み直し）。
[[nodiscard]] constexpr bool absent_from_disk(DiskState disk) noexcept
{
    switch (disk)
    {
    case DiskState::agreed:
    case DiskState::unverified:
    case DiskState::diverged:
        return false;
    case DiskState::missing:
    case DiskState::unwritten:
        return true;
    }
    std::unreachable();
}

// 1 度でも在ったファイルの名前か。書く前の名前はタブの一覧（FR-009）と閉じたファイルの履歴に
// 残さず、外で消えた扱い（missing）にもしない（#2251）。
[[nodiscard]] constexpr bool ever_on_disk(DiskState disk) noexcept
{
    switch (disk)
    {
    case DiskState::agreed:
    case DiskState::unverified:
    case DiskState::diverged:
    case DiskState::missing:
        return true;
    case DiskState::unwritten:
        return false;
    }
    std::unreachable();
}
} // namespace nenenib::application
