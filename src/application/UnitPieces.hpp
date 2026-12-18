#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace nenenib::application
{
// 脇に残す単位（FormattedUnit）の編集の列の形（#2243）。本文の写しは持たず、編集ごとの「手前の
// 編集の終わりからの隔たり・消した長さ・入れた長さ」の 3 つの数だけを可変長の数（7 bit ずつ）で
// 詰めて持つ（10 万行の `:%s` でも 1 編集に数バイト）。本文が要るときは履歴の単位の removed と
// inserted から切る（EditorController::formatted_pieces_at）。区間は単位の始まり at からの位置。
class UnitPieces
{
  public:
    UnitPieces() = default;
    UnitPieces(core::Offset at, std::span<const core::VimBlockEdit> pieces);

    // 列を始まりの順に読み、編集の前の本文の上の区間と入れた長さを visit(range, inserted) に渡す。
    // visit が偽を返したら、そこで止める（もう 1 つの枠の位置は、位置より後ろの編集を読まない）。
    template <class Visit> void each(core::Offset at, Visit &&visit) const
    {
        std::size_t read = 0;
        std::size_t end = at.value;
        while (read < bytes_.size())
        {
            const std::size_t begin = end + number_at(read);
            end = begin + number_at(read);
            const std::size_t inserted = number_at(read);
            if (!visit(core::OffsetRange{core::Offset{begin}, core::Offset{end}}, inserted))
            {
                return;
            }
        }
    }

  private:
    void push_number(std::size_t value);
    [[nodiscard]] std::size_t number_at(std::size_t &read) const noexcept;

    std::vector<std::uint8_t> bytes_;
};
} // namespace nenenib::application
