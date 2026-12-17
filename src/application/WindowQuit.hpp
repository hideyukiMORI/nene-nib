#pragma once

#include <cstdint>

namespace nenenib::application
{
// Ex の `:qa` `:qa!` `:wqa` `:xa` が窓を閉じる頼み（#2202・施主決定 D160 の 1）。× で窓を閉じたとき
// と同じ道（ui の end_window → leave(window_closed)）で閉じ、次の起動でタブが戻る。checked は
// controller が未保存のタブが無いのを確かめた後（ui は × と同じく exit_plan に従う）、discarding は
// `:qa!` で未保存の変更を捨てる（ui は確かめずに leave し、捨てたことにする）。
enum class WindowQuit : std::uint8_t
{
    checked,
    discarding
};
} // namespace nenenib::application
