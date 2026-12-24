#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

namespace nenenib::core
{
// Tab の幅（Vim の 'tabstop'・施主決定 D185 D186・ADR 0034 の 2026-12-24 の追補）。1〜9999 だけを
// 作れる（CPP-007）ので、剰余の 0 除算は起きない。既定の正本は設定（EditorSettings.indent）、文書に
// 効く値は indent_for の 1 本が決め、桁と描画が読むのは本文 TextBuffer::tab_stop の 1 つ。
class TabStop final
{
  public:
    // Vim と同じ範囲（0 と負は E487・10000 以上は E474）。
    static constexpr std::size_t lowest = 1;
    static constexpr std::size_t highest = 9999;

    // Vim の既定の 8。設定を変えない人の表示と打鍵はこの値のまま。
    [[nodiscard]] static constexpr TabStop standard() noexcept
    {
        return TabStop{8};
    }

    // 範囲の外は値なし。
    [[nodiscard]] static constexpr std::optional<TabStop> of(std::size_t columns) noexcept
    {
        if (columns < lowest || columns > highest)
        {
            return std::nullopt;
        }
        return TabStop{static_cast<std::uint16_t>(columns)};
    }

    [[nodiscard]] constexpr std::size_t columns() const noexcept
    {
        return columns_;
    }

    // 行頭から column 桁（0 始まり）に置いた Tab が次の止まりまで伸ばす桁の数。
    [[nodiscard]] constexpr std::size_t advance(std::size_t column) const noexcept
    {
        return columns() - (column % columns());
    }

  private:
    explicit constexpr TabStop(std::uint16_t columns) noexcept : columns_(columns) {}

    // 16 bit に置く（TextBuffer の末尾の詰め物に収まり、本文の値の大きさが変わらない）。
    std::uint16_t columns_;
};

[[nodiscard]] constexpr bool operator==(TabStop left, TabStop right) noexcept
{
    return left.columns() == right.columns();
}
} // namespace nenenib::core
