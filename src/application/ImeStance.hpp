#pragma once

#include "CommandInput.hpp"
#include "ImeMode.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::application
{
// IME をどうするかの構え（ADR 0061 の決定 1）。決めるのは ime_stance_of の 1 本で、ui は frame に
// 載った値の変わり目を実行するだけ。値が増えたら写し先の足りない `switch` が落ちる（CPP-002）。
enum class ImeStance : std::uint8_t
{
    // 使う人が残した状態に戻す（通常モードと Vim の INSERT で、入力行が無いとき）。
    as_left,
    // 閉じたままにする（Vim の NORMAL / VISUAL で、入力行が無いとき）。
    closed,
    // 入るときに 1 度閉じて、あとは使う人に任せる（入力行が開いているとき。Ctrl+P の面は D32・
    // Ex の行と検索の行は D57）。
    closed_once
};

// 編集のモード・Vim のモード・開いている入力・エクスプローラーの面の焦点から構えを決める純関数
// （ADR 0061 の決定 1）。入力があれば入力の種類が決め、無ければ面に焦点がある間は閉じたまま
// （NORMAL と同じ・ADR 0162 の決定 4）、どれでもなければモードが決める。Vim のモードで重なる鍵を
// Windows の側に合わせる答え（ImeMode の keys）なら、NORMAL と VISUAL でも使う人に任せる（ADR 0210
// の決定 3）。
[[nodiscard]] ImeStance ime_stance_of(const ImeMode &mode, const std::optional<CommandInput> &input,
                                      bool explorer_focused);

// 設定の面が開いている間の構え（#1836）。decided は ime_stance_of の値。面の探す欄に日本語も
// 打てるよう、閉じたままにする構え（Vim の NORMAL など）だけを「閉じ直さずに使う人に任せる」
// （closed_once・入力行の種類は変わらないので ui は閉じない）に替える。ほかはそのまま。
[[nodiscard]] ImeStance ime_stance_in_settings(ImeStance decided) noexcept;
} // namespace nenenib::application
