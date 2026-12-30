#pragma once

#include <windows.h>

#include <string>
#include <utility>

namespace nenenib::ui::win32
{
// 箱が出てから答えられるまでの長さ（D204・約 0.5 秒）。TaskDialog の合図は約 200 ms ごとなので、
// 実際に開くのはこれを過ぎた最初の合図。
inline constexpr WPARAM answer_delay_milliseconds = 500;

// 答えを受けてよいか。経過は箱の合図（TDN_TIMER）が渡す値で、時計は読まない（ARC-007）。
// Enter か Space が押されたままの間は、くり返しの 1 打が答えになるので開かない。
[[nodiscard]] constexpr bool answers_open(WPARAM elapsed, bool answer_key_held) noexcept
{
    return elapsed >= answer_delay_milliseconds && !answer_key_held;
}

// 「格子で表示しますか」の箱の合図の受け手（ADR 0140 の 2026-12-30 の追補）。箱が出来たときに
// ボタンを全部押せなくし、answers_open になった最初の合図で押せるように戻す。無効のボタンには
// キーが届かないので、その間のキーは溜まらない。TaskDialogIndirect はここから呼ばない
// （comctl32 の v6 を持たない試験が、箱を出さずにこの型だけを確かめる）。
class DisplayQuestionBox
{
  public:
    // first_label は先頭のボタンの文字。押せるように戻したとき、そのボタンへ focus を移す。
    explicit DisplayQuestionBox(std::wstring first_label) : first_label_(std::move(first_label)) {}

    // TASKDIALOGCONFIG::pfCallback。context は箱が開いている間生きている DisplayQuestionBox。
    static HRESULT CALLBACK pfCallback(HWND box, UINT event, WPARAM word, LPARAM data,
                                       LONG_PTR context) noexcept;
    void notified(HWND box, UINT event, WPARAM word) noexcept;

  private:
    std::wstring first_label_;
    bool opened_ = false;
};
} // namespace nenenib::ui::win32
