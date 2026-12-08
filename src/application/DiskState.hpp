#pragma once

#include <cstdint>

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
    missing
};
} // namespace nenenib::application
