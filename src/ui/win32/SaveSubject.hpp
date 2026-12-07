#pragma once

#include "DisplayLanguage.hpp"

#include <string_view>

namespace nenenib::ui::win32
{
// 「保存しますか」の箱が何の言葉で何について聞くか（ADR 0202 の決定 6）。language は文の言語
// （#1019）、name は文の置き場 {0} に入るファイル名で、置き場の無い文では空のまま。ask_save の
// 引数を 4 つまでに保つための束。
struct SaveSubject
{
    core::DisplayLanguage language;
    std::string_view name = {};
};
} // namespace nenenib::ui::win32
