#pragma once

#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundWaves.hpp"

#include <optional>

namespace nenenib::adapters::win32
{
// タイプライターの音の素材を渡す口（ADR 0211 の決定 7・#2249 の段 S2）。Win32TypingSound が worker
// の 仕事の中で 1 種類ぶんずつ読む。段 S3 は exe に埋めた RCDATA を読む関数で作る。いまの製品は
// absent（音なし）だけ。
class TypingSoundSource final
{
  public:
    // 種類の素材を返す。worker のスレッドから呼ばれる。読めなければ値なし。
    using Read = std::optional<TypingSoundWaves> (*)(core::TypingSoundKind kind);

    // 音の入っていないビルド。
    [[nodiscard]] static constexpr TypingSoundSource absent() noexcept
    {
        return TypingSoundSource{nullptr};
    }
    explicit constexpr TypingSoundSource(Read read) noexcept : read_(read) {}

    // 合成ルートが controller に渡す、このビルドに音が入っているかの値（ADR 0211 の決定 1）。
    [[nodiscard]] constexpr core::TypingSoundMaterial material() const noexcept
    {
        return read_ == nullptr ? core::TypingSoundMaterial::absent
                                : core::TypingSoundMaterial::included;
    }
    [[nodiscard]] std::optional<TypingSoundWaves> waves(core::TypingSoundKind kind) const
    {
        return read_ == nullptr ? std::nullopt : read_(kind);
    }

  private:
    Read read_;
};
} // namespace nenenib::adapters::win32
