#pragma once

#include "PaletteRowLayouts.hpp"

#include <cstddef>

namespace nenenib::ui::win32
{
// 補完の面の文字組みの保持（#2337）。rows は行の種類の単語・名前・補足（PaletteTextRole
// の焼き方）、 marks
// は焼き方が違う物（当たった字を太字にした名前と説明の欄の折り返す文・鍵の文字列の頭に印の 1
// バイト）。捨てるのは両方まとめて（書式の作り直し・面を閉じたとき）。
class CompletionLayouts final
{
  public:
    // それぞれの上限。8 行の印・名前・補足と、送ったときの前後の行。
    static constexpr std::size_t retained = 64;

    [[nodiscard]] PaletteRowLayouts &rows() noexcept
    {
        return rows_;
    }
    [[nodiscard]] PaletteRowLayouts &marks() noexcept
    {
        return marks_;
    }
    void clear()
    {
        rows_.clear();
        marks_.clear();
    }
    [[nodiscard]] std::size_t size() const noexcept
    {
        return rows_.size() + marks_.size();
    }

  private:
    PaletteRowLayouts rows_{retained};
    PaletteRowLayouts marks_{retained};
};
} // namespace nenenib::ui::win32
