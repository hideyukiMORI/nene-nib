#pragma once

#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "IdlePlayKind.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace nenenib::core
{
// どの案を出すかの選び（ADR 0203 の決定 3・7.1・D135・段 2）。設定は `features=` の名前（甲）で、
// 案ごとの名前 idleplay_ink・idleplay_pen・idleplay_unravel がどれも既定オン。オンの案が 1 つなら
// その案、2 つ以上ならその中から種で選ぶ（同じ案を 2 回続けない）。時計・乱数に触れない
// （ARC-007・種は合図が運ぶ）。

// 案の並び（IdlePlayKind の宣言の順・全部の値）。値を足すと下の static_assert が落ちる。
inline constexpr std::array<IdlePlayKind, 2> idle_play_kind_order{IdlePlayKind::ink,
                                                                  IdlePlayKind::pen};

// 案の機能の名前（`features=` の行）。C の idle_play_unravel は段 3 が unravel
// を足すまで、どの案にも 当たらない（名前がオンでも選ばれない）。
[[nodiscard]] constexpr EditorFeature idle_play_feature(IdlePlayKind kind) noexcept
{
    switch (kind)
    {
    case IdlePlayKind::ink:
        return EditorFeature::idle_play_ink;
    case IdlePlayKind::pen:
        return EditorFeature::idle_play_pen;
    }
    return EditorFeature::idle_play;
}

// 案の並びが宣言の順に全部の値を持つ（並びの次の値は案ではない・宣言の外の値は switch を抜ける）。
[[nodiscard]] consteval bool idle_play_kind_order_complete() noexcept
{
    for (std::size_t index = 0; index < idle_play_kind_order.size(); ++index)
    {
        if (static_cast<std::size_t>(idle_play_kind_order.at(index)) != index)
        {
            return false;
        }
    }
    return idle_play_feature(static_cast<IdlePlayKind>(idle_play_kind_order.size())) ==
           EditorFeature::idle_play;
}
static_assert(idle_play_kind_order_complete(),
              "idle_play_kind_order lists every IdlePlayKind in declaration order");

// 設定でオンの案（並びの順）。全体の idleplay は見ない（呼び手の数える場面が見る）。
[[nodiscard]] std::vector<IdlePlayKind> idle_play_kinds(const EditorSettings &settings);

// オンの案が 1 つでも在るか（数える場面の読み・集合を作らない）。
[[nodiscard]] bool idle_play_any_kind(const EditorSettings &settings) noexcept;

// 始めるときの案。0 なら空、1 つならその案、2 つ以上なら last（前の回の案）を除いた中から
// mixed32(seed) で選ぶ。last が集合に無ければ除かない。
[[nodiscard]] std::optional<IdlePlayKind> idle_play_kind_chosen(std::span<const IdlePlayKind> kinds,
                                                                std::uint32_t seed,
                                                                std::optional<IdlePlayKind> last);
} // namespace nenenib::core
