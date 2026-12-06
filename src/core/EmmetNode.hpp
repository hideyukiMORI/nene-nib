#pragma once

#include "EmmetAttribute.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace nenenib::core
{
// 省略記法の木の 1 つの節（ADR 0201 の決定 2）。読んだ直後は組 `( )`（group）と回数 `*N`（repeat）
// を持ち、展開の段（emmet_resolved）が回数を広げ・組を親へ開き・別名と省いたタグを解いた後は、名前
// のある要素か、名前も属性も無い文字だけの節（`{text}`・`<!DOCTYPE html>`）だけが残る。根は名前の無
// い組で、子が展開の並び。
struct EmmetNode
{
    std::string name;
    std::vector<EmmetAttribute> attributes;
    std::optional<std::string> text;
    std::size_t repeat = 1;
    bool self_closing = false;
    bool group = false;
    std::vector<EmmetNode> children;
};
} // namespace nenenib::core
