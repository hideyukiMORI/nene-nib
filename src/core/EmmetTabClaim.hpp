#pragma once

#include <cstddef>

namespace nenenib::core
{
// Tab が取った省略記法（#2366）。replaced は置き換えの始まり、abbreviation は展開する記法の始まり
// で、どちらも EmmetTabRequest::before の中の位置。HTML の `<div|` だけ replaced が `<` を指し、
// abbreviation はその次（VS Code の `<(\w+)$` の枝・`<<div></div>` にしない）。
struct EmmetTabClaim
{
    std::size_t replaced = 0;
    std::size_t abbreviation = 0;
};
} // namespace nenenib::core
