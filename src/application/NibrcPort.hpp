#pragma once

#include "FilePath.hpp"
#include "NibrcFailure.hpp"
#include "NibrcSource.hpp"
#include "NibrcWriteFailure.hpp"

#include <expected>
#include <optional>
#include <span>
#include <string_view>

namespace nenenib::application
{
// 手で書くカスタマイズのファイル `.nibrc` の口（ADR 0206 の決定 2・#2373 の段 2）。置き場は 2
// つで、 先に在った 1 枚だけを読む（`%USERPROFILE%\.nibrc`、無ければ
// `%USERPROFILE%\.config\nib\nibrc`・ D174）。どちらも無ければ値なし。呼ぶのは起動の 1
// 回（窓が最初の frame を描いた後の合図 ReadNibrc）と、Nib の中で `.nibrc` を保存した後の 1 回
// （#2472）と、設定を書いた後の行の書き直しの直前（#2200 の段 4・`.nibrc`
// を読んで重ねた窓だけ）で、
// 開く・切り替え・ほかのファイルの保存・打鍵の道では呼ばない（verify_quiet_paths）。
//
// rewrite（段 4）は行の書き直しを置く 1 本。lock を取って読み直し、中身が seen（直前の read の
// 答え）のままのときだけ bytes を書く。違えば changed で何も書かず、呼び手が読み直して当て直す。
// タブの保存は FilePort の道のままで、ここを通らない（ADR 0206 の段 4 の追補）。
//
// 段 3a（#2443）の 2 つ: places は置き場の列（読む順・USERPROFILE が分からなければ空）で、
// 「`.nibrc` のタブか」を core::same_folder の畳み方で比べるために読む（ファイルに触れない）。found
// は 「カスタマイズを開く」が開く置き場で、read
// と同じ決め（読みが「無い」と答えなかった最初の置き場・
// 在るのに読めない・大きすぎる置き場もここで止まる）。どちらも無ければ値なし。呼ぶのはその
// 操作と、置き場の 1 つへ保存するとき（今効く 1 枚か・#2472）だけ。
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
    [[nodiscard]] virtual std::span<const core::FilePath> places() const noexcept = 0;
    [[nodiscard]] virtual std::optional<core::FilePath> found() = 0;
    [[nodiscard]] virtual std::expected<void, NibrcWriteFailure>
    rewrite(const NibrcSource &seen, std::string_view bytes) = 0;
};
} // namespace nenenib::application
