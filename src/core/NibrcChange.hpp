#pragma once

#include "EditorSettings.hpp"

namespace nenenib::core
{
// 画面や `:set` が変えた設定の前と後（`.nibrc` の書き直し nibrc_rewritten が読む・#2326）。before
// は 変える前の効いている値（settings.vN に `.nibrc` を重ねた値）。
struct NibrcChange
{
    EditorSettings before;
    EditorSettings after;
};
} // namespace nenenib::core
