#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace nenenib::application
{
// ゴーストの字（ADR 0200 の決定 1・#2137）。typed は Tab の確定が置き換える範囲の始まりから
// キャレットまでの本文、inserted は Tab の確定で入る平文。inserted が typed でバイト列のまま
// 始まる（大小を区別する）ときの残りの最初の行（CR か LF の手前まで）で、始まらないか残りが空なら
// 値なし。
[[nodiscard]] std::optional<std::string> ghost_remainder(std::string_view typed,
                                                         std::string_view inserted);
} // namespace nenenib::application
