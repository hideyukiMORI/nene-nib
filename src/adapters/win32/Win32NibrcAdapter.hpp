#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "NibrcFailure.hpp"
#include "NibrcPort.hpp"
#include "NibrcSource.hpp"
#include "SealedBytes.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace nenenib::adapters::win32
{
// `.nibrc` の置き場（ADR 0206 の決定 1・D174）。`%USERPROFILE%\.nibrc`、無ければ
// `%USERPROFILE%\.config\nib\nibrc`
// の順。環境変数を読むのはここだけ（ARC-007）で、`XDG_CONFIG_HOME` は読まない。USERPROFILE
// が無いか絶対の経路でなければ空の列（読む物が無い起動と同じ）。
[[nodiscard]] std::vector<core::FilePath> home_nibrc_places();

// 置き場の列を順に見て、先に在った 1 枚だけを FilePort で読む（混ぜない）。上限は
// core::nibrc_byte_limit で、超えれば全体を読まずに too_large。シンボリックリンクは読むだけなら
// 実体を追う（CreateFileW の既定）。無い置き場は次へ進み、在るのに読めなければそこで止まる（次の
// 置き場へ逃げない・どちらを読むかは在るかだけで決まる）。バイト列は BOM も改行もそのまま返す。
class Win32NibrcAdapter final : public application::NibrcPort
{
  public:
    Win32NibrcAdapter(application::FilePort &files, std::vector<core::FilePath> places);
    [[nodiscard]] std::expected<std::optional<application::NibrcSource>, application::NibrcFailure>
    read() override;
    [[nodiscard]] std::span<const core::FilePath> places() const noexcept override;
    [[nodiscard]] std::optional<core::FilePath> found() override;

  private:
    // read と found の決めの 1 本（#2443）。置き場の列を順に読み、「無い」と答えなかった最初の
    // 置き場の位置とその読みの答え。どれも無ければ値なし。
    using Present =
        std::pair<std::size_t, std::expected<core::SealedBytes, application::FileFailure>>;
    [[nodiscard]] std::optional<Present> first_present();

    application::FilePort &files_;
    std::vector<core::FilePath> places_;
};
} // namespace nenenib::adapters::win32
