#pragma once

#include "TypingSound.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundState.hpp"

#include <optional>

namespace nenenib::application
{
// タイプライターの音の唯一の入口（ADR 0211 の決定 1）。どの打鍵で何を鳴らすかは controller が決め、
// 音を出すのは実装（src/adapters/win32）だけ（ARC-007）。どの口も待たずに戻る。設定がオフの間は
// どれも呼ばない（決定 8）。
class TypingSoundPort
{
  public:
    TypingSoundPort() = default;
    virtual ~TypingSoundPort() = default;
    TypingSoundPort(const TypingSoundPort &) = delete;
    TypingSoundPort(TypingSoundPort &&) = delete;
    TypingSoundPort &operator=(const TypingSoundPort &) = delete;
    TypingSoundPort &operator=(TypingSoundPort &&) = delete;

    // このビルドに音が入っているか。偽なら設定がオンでも準備も再生も頼まない。
    [[nodiscard]] virtual bool available() const noexcept = 0;
    // 種類 kind の音の準備を頼む（前の種類は捨てる）。
    [[nodiscard]] virtual TypingSoundState prepare(core::TypingSoundKind kind) = 0;
    // 1 音を鳴らす。準備が済んでいなければ鳴らさずに捨て、ためない。休んでいれば起こすのを頼み、
    // この音は捨てる（preparing）。
    [[nodiscard]] virtual TypingSoundState play(core::TypingSound sound) = 0;
    // 30 秒の合図（決定 3）。前の合図の後に play が無ければ休む。何度呼んでも同じ。
    virtual void rest() = 0;
    // 裏の仕事の結果（準備・休み・再開）を 1 つ引く。届いていなければ値なし。
    [[nodiscard]] virtual std::optional<TypingSoundState> collect() = 0;
    // 準備した物を放す（設定をオフにした）。
    virtual void release() = 0;
};
} // namespace nenenib::application
