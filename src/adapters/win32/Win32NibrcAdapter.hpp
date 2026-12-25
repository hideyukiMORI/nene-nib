#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "NibrcFailure.hpp"
#include "NibrcPort.hpp"
#include "NibrcSource.hpp"
#include "NibrcWriteFailure.hpp"
#include "SealedBytes.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string_view>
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
    // lock は書き直しどうしの lock のファイル（設定の置き場の `nibrc.lock`・ホームには作らない・
    // 採用案 §4）。値なしなら書き直しは unwritable。
    Win32NibrcAdapter(application::FilePort &files, std::vector<core::FilePath> places,
                      std::optional<core::FilePath> lock);
    [[nodiscard]] std::expected<std::optional<application::NibrcSource>, application::NibrcFailure>
    read() override;
    [[nodiscard]] std::span<const core::FilePath> places() const noexcept override;
    [[nodiscard]] std::optional<core::FilePath> found() override;
    // 書くのは FilePort::write の 1 本（シンボリックリンクは実体を置き換え、一時ファイルの名前と
    // 回収は ADR 0135 の 1 か所）。読み取り専用の属性は外さない。
    [[nodiscard]] std::expected<void, application::NibrcWriteFailure>
    rewrite(const application::NibrcSource &seen, std::string_view bytes) override;

  private:
    // read と found の決めの 1 本（#2443）。置き場の列を順に読み、「無い」と答えなかった最初の
    // 置き場の位置とその読みの答え。どれも無ければ値なし。
    using Present =
        std::pair<std::size_t, std::expected<core::SealedBytes, application::FileFailure>>;
    [[nodiscard]] std::optional<Present> first_present();

    application::FilePort &files_;
    std::vector<core::FilePath> places_;
    std::optional<core::FilePath> lock_;
};
} // namespace nenenib::adapters::win32
