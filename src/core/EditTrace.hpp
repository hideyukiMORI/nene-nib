#pragma once

#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PiecesTop.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace nenenib::core
{
// 履歴の 1 単位（HistoryUnit）を組んだ編集の列の形（#2243・#2384 で脇の表から履歴の件の中へ
// 移した）。単位の本文は畳んだ 1 区間の Edit のままで、これは本文の写しを持たず、編集ごとの「手前の
// 編集の終わりからの隔たり・消した長さ・入れた長さ」の 3 つの数だけを可変長の数（7 bit ずつ）で
// 詰めて持つ（10 万行の `:%s` でも 1 編集に数バイト）。本文が要るときは単位の removed と inserted
// から切る。区間は単位の始まり at（単位の Edit の at）からの位置。top は当てる・戻すときの操作中の
// 枠の窓の先頭。時刻・OS に触れない（ARC-003）。
class EditTrace
{
  public:
    EditTrace(Offset at, std::span<const VimBlockEdit> pieces, PiecesTop top);

    // 列を始まりの順に読み、編集の前の本文の上の区間と入れた長さを visit(range, inserted) に渡す。
    // at は単位の Edit の at。visit が偽を返したら、そこで止める（もう 1 つの枠の位置は、位置より
    // 後ろの編集を読まない）。
    template <class Visit> void each(Offset at, Visit &&visit) const
    {
        std::size_t read = 0;
        std::size_t end = at.value;
        while (read < bytes_.size())
        {
            const std::size_t begin = end + number_at(read);
            end = begin + number_at(read);
            const std::size_t inserted = number_at(read);
            if (!visit(OffsetRange{Offset{begin}, Offset{end}}, inserted))
            {
                return;
            }
        }
    }

    [[nodiscard]] PiecesTop top() const noexcept;

  private:
    void push_number(std::size_t value);
    [[nodiscard]] std::size_t number_at(std::size_t &read) const noexcept;

    std::vector<std::uint8_t> bytes_;
    PiecesTop top_;
};
} // namespace nenenib::core
