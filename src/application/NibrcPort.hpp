#pragma once

#include "NibrcFailure.hpp"
#include "NibrcSource.hpp"

#include <expected>
#include <optional>

namespace nenenib::application
{
// 手で書くカスタマイズのファイル `.nibrc` の口（ADR 0206 の決定 2・#2373 の段 2）。置き場は 2
// つで、 先に在った 1 枚だけを読む（`%USERPROFILE%\.nibrc`、無ければ
// `%USERPROFILE%\.config\nib\nibrc`・ D174）。どちらも無ければ値なし。呼ぶのは起動の 1
// 回（窓が最初の frame を描いた後の合図
// ReadNibrc）だけで、開く・切り替え・保存・打鍵の道では呼ばない（verify_quiet_paths）。書く口は
// 段 3（Nib の中の保存）で足す。
class NibrcPort
{
  public:
    NibrcPort() = default;
    virtual ~NibrcPort() = default;
    NibrcPort(const NibrcPort &) = delete;
    NibrcPort(NibrcPort &&) = delete;
    NibrcPort &operator=(const NibrcPort &) = delete;
    NibrcPort &operator=(NibrcPort &&) = delete;

    [[nodiscard]] virtual std::expected<std::optional<NibrcSource>, NibrcFailure> read() = 0;
};
} // namespace nenenib::application
