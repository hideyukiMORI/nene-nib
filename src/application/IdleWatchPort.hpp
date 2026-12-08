#pragma once

#include "IdleSurroundings.hpp"

#include <cstdint>

namespace nenenib::application
{
// 起動画面の放置を見る OS の口（ADR 0203 の決定 1・2）。input_serial は OS が数えている最後の入力の
// 番号（OS の最後の入力の時点の値・等しいかだけで比べる値で、時刻としては読まない）、surroundings
// は 電源・全画面のアプリ・リモートの画面の様子。読むのは ui の窓だけで（30 秒の合図・演出の最中の
// 動きの合図・押しを捨てるとき）、打鍵とマウスの動きの道では読まない。application は値を合図で
// 受けるだけで、この口を呼ばない。実装は src/adapters/win32 だけが持つ（ARC-003 / ARC-007）。
class IdleWatchPort
{
  public:
    IdleWatchPort() = default;
    virtual ~IdleWatchPort() = default;
    IdleWatchPort(const IdleWatchPort &) = delete;
    IdleWatchPort(IdleWatchPort &&) = delete;
    IdleWatchPort &operator=(const IdleWatchPort &) = delete;
    IdleWatchPort &operator=(IdleWatchPort &&) = delete;

    [[nodiscard]] virtual std::uint32_t input_serial() noexcept = 0;
    [[nodiscard]] virtual core::IdleSurroundings surroundings() noexcept = 0;
};
} // namespace nenenib::application
