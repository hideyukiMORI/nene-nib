#pragma once

#include "FilePath.hpp"
#include "FilePort.hpp"
#include "NibrcFailure.hpp"
#include "NibrcPort.hpp"
#include "NibrcSource.hpp"

#include <expected>
#include <optional>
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

  private:
    application::FilePort &files_;
    std::vector<core::FilePath> places_;
};
} // namespace nenenib::adapters::win32
