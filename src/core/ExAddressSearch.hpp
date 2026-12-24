#pragma once

#include "ExAddressSearchKind.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace nenenib::core
{
// Ex の番地の検索 1 つ（#2084・ADR 0168 の追補）。pattern は打った区切りの間の字のまま（`\/` `\?`
// `\&` は空）。closed は閉じる区切りがあったか（パターンも閉じる区切りも無い `:/`
// だけが、前の検索の 行の足しを使い直す・Vim の do_search）。line_offset
// は閉じる区切りにぴったり続く足し（`/pat/+1`）で、 検索が覚え（後の `n`
// も使う）、当たりの行に足して本文の中へ寄せる。offset はその後ろの足しの和で、
// 番地だけに効く（`/pat/ +1`・`/pat/+1+2` の 2）。どの値も単独で妥当なので公開
// aggregate（CPP-003）。
struct ExAddressSearch
{
    ExAddressSearchKind kind;
    std::string pattern;
    bool closed;
    std::optional<std::int64_t> line_offset;
    std::int64_t offset;
};
} // namespace nenenib::core
