#pragma once

#include "TabStop.hpp"
#include "VimIndent.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 文書ごとの字下げの上書き（`:setlocal`・#2463・ADR 0196 の 2026-12-24 の追補）。値の無い項目は
// 設定の既定（EditorSettings.indent）に従う。文書の値 application::Document が 1 つ持ち、設定にも
// 一覧（session）にも自動退避にも書かない。
struct IndentOverride
{
    std::optional<std::size_t> shift_width = std::nullopt;
    std::optional<bool> expand_tab = std::nullopt;
    std::optional<std::int32_t> soft_tab_stop = std::nullopt;
    std::optional<TabStop> tab_stop = std::nullopt;
};

[[nodiscard]] constexpr bool operator==(const IndentOverride &left,
                                        const IndentOverride &right) noexcept
{
    return left.shift_width == right.shift_width && left.expand_tab == right.expand_tab &&
           left.soft_tab_stop == right.soft_tab_stop && left.tab_stop == right.tab_stop;
}

// 文書に効く字下げの値を決める 1 本（上書き → 設定の既定）。
[[nodiscard]] constexpr VimIndent indent_for(VimIndent standard,
                                             const IndentOverride &local) noexcept
{
    standard.shift_width = local.shift_width.value_or(standard.shift_width);
    standard.expand_tab = local.expand_tab.value_or(standard.expand_tab);
    standard.soft_tab_stop = local.soft_tab_stop.value_or(standard.soft_tab_stop);
    standard.tab_stop = local.tab_stop.value_or(standard.tab_stop);
    return standard;
}

// change が値を持つ項目だけを local に重ねる（`:setlocal`）。
[[nodiscard]] constexpr IndentOverride overridden_with(IndentOverride local,
                                                       const IndentOverride &change) noexcept
{
    local.shift_width = change.shift_width.has_value() ? change.shift_width : local.shift_width;
    local.expand_tab = change.expand_tab.has_value() ? change.expand_tab : local.expand_tab;
    local.soft_tab_stop =
        change.soft_tab_stop.has_value() ? change.soft_tab_stop : local.soft_tab_stop;
    local.tab_stop = change.tab_stop.has_value() ? change.tab_stop : local.tab_stop;
    return local;
}

// change が値を持つ項目の上書きを local から外す（`:set` は既定を変え、今の文書も既定に従う）。
[[nodiscard]] constexpr IndentOverride override_released(IndentOverride local,
                                                         const IndentOverride &change) noexcept
{
    local.shift_width = change.shift_width.has_value() ? std::nullopt : local.shift_width;
    local.expand_tab = change.expand_tab.has_value() ? std::nullopt : local.expand_tab;
    local.soft_tab_stop = change.soft_tab_stop.has_value() ? std::nullopt : local.soft_tab_stop;
    local.tab_stop = change.tab_stop.has_value() ? std::nullopt : local.tab_stop;
    return local;
}
} // namespace nenenib::core
