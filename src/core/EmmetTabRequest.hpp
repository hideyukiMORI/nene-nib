#pragma once

#include "EmmetSyntax.hpp"
#include "EmmetTabPlace.hpp"

#include <string_view>

namespace nenenib::core
{
// 通常モードの Tab で Emmet を広げるかを問う材料（#2366・ADR 0201 の 2026-12-18 の追補 3）。
// before は省略記法を切り出す窓（行頭か窓の頭からキャレットまで）、earlier は窓の手前の字（行を
// またぐ・最大 emmet_tab_backtrack_limit バイト・VS Code の位置の検査が遡る分）、after はキャレット
// から行の終わりまで（改行を含まない）。
struct EmmetTabRequest
{
    std::string_view earlier;
    std::string_view before;
    // before が行頭から始まるか（偽は窓が行の途中で切れた）。
    bool line_head = true;
    std::string_view after;
    EmmetSyntax syntax = EmmetSyntax::html;
    EmmetTabPlace place = EmmetTabPlace::text;
    // 厳しい線（`features=emmetstrict`・D177 の (1)）。
    bool strict = false;
};
} // namespace nenenib::core
