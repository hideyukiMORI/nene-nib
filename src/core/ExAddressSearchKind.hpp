#pragma once

#include <cstdint>

namespace nenenib::core
{
// Ex の番地の検索の種類（Vim の get_address の `/` `?` `\`・#2084）。forward と backward は打った
// パターンの検索、ほかは覚えているパターンの検索で、向きも足しも覚え直さない。
enum class ExAddressSearchKind : std::uint8_t
{
    // `/pat/`
    forward,
    // `?pat?`
    backward,
    // `\/`（最後の検索のパターンで下へ・Vim の RE_SEARCH）
    last_forward,
    // `\?`（同じパターンで上へ）
    last_backward,
    // `\&`（前の置換のパターンで下へ・Vim の RE_SUBST）
    substitute
};
} // namespace nenenib::core
