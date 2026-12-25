#pragma once

#include "EditorSettings.hpp"

#include <functional>
#include <map>
#include <string>

namespace nenenib::core
{
// 画面や `:set` が変えた設定の前と後（`.nibrc` の書き直し nibrc_rewritten が読む・#2326）。before
// は 変える前の効いている値（settings.vN に `.nibrc` を重ねた値）。pending は前に書けなかった値の
// 残り（鍵 → そのとき行にあった値・NibrcRewrite::pending の写し・#2483）で、行の値がそのときの
// ままの物だけをもう一度当てる。
struct NibrcChange
{
    EditorSettings before;
    EditorSettings after;
    std::map<std::string, std::string, std::less<>> pending{};
};
} // namespace nenenib::core
