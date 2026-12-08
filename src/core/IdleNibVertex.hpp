#pragma once

namespace nenenib::core
{
// ペン先の形の 1 点（ADR 0203 の決定 6）。先端を原点に、ペン先の高さを 1 とする単位（y は下が正・
// 先端が下を向いた形で、胴は y が負の側）。公開 aggregate（CPP-003）。
struct IdleNibVertex
{
    float x = 0.0F;
    float y = 0.0F;
};
} // namespace nenenib::core
