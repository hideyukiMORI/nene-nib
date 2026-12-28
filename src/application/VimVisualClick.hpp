#pragma once

#include <cstdint>

namespace nenenib::application
{
// VISUAL の間の本文のふつうのクリックの扱い（#2501・Vim 9.1 の測定）。次の 1 キーの待ちの種類で
// 決まり、決めるのは EditorControllerView.cpp の vim_visual_click の 1 か所。
enum class VimVisualClick : std::uint8_t
{
    // VISUAL を抜けて押した字へ動く（待ちが無い・`[` `]` `\`・#2188）。
    leaves,
    // 押しは待ちの引数として食べられ、待ちだけを捨てる（`f` `r` `i` `"` など）。
    keeps,
    // `g` の待ちで、錨と違う行を押した。VISUAL のまま押した字へ伸ばす。
    extends,
    // `g` の待ちで、錨と同じ行を押した。押した字まで伸ばした選択を残して抜ける。
    extends_and_leaves
};
} // namespace nenenib::application
