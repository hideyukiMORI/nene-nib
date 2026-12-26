#pragma once

#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundWaves.hpp"

#include <optional>

namespace nenenib::adapters::win32
{
// タイプライターの音の素材を渡す口（ADR 0211 の決定 7）。Win32TypingSound が worker の仕事の中で
// 1 種類ぶんずつ読む。製品は exe に埋めた音を読む embedded_typing_sounds を渡し、absent
// （音なし）は試験だけが使う。
class TypingSoundSource final
{
  public:
    // 種類の素材を返す。worker のスレッドから呼ばれる。読めなければ値なし。
    using Read = std::optional<TypingSoundWaves> (*)(core::TypingSoundKind kind);

    // 音の入っていないビルド（製品には無い）。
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
