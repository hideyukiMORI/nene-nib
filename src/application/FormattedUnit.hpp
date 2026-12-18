#pragma once

#include "AutosaveId.hpp"
#include "Edit.hpp"
#include "HistoryDirection.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PiecesTop.hpp"
#include "UnitPieces.hpp"
#include "VimBlockEdit.hpp"

#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::application
{
// 整形が積んだ undo の単位と、その単位を組んだ編集の列（#1997 の 2 回目のレビュー P1・ADR 0191 の
// 決定 7）。履歴の単位は畳んだ 1 区間しか持たないので、`u` `Ctrl-r`（通常モードの Ctrl+Z / Ctrl+Y）
// でマークともう 1 つの枠を編集ごとに直すために controller が脇に残す。ふつうの単位は持たない
// （履歴の 1 単位の大きさと打鍵の道は変えない）。document は退避番号、index は履歴の中の位置。
// at・removed_length・restore は積んだ単位の編集の始まり・消した長さ・戻り先で、単位の本文の写しは
// 持たない（3 回目のレビュー P3）。pieces は編集の前の本文の上の重ならない区間を始まりの順に並べた
// 列の形（区間と入れた長さだけで、本文は持たない・#2243）。引くときは、履歴の単位の removed と
// inserted の区間の外の本文が一致し長さが合うかで照合する（同じ位置に別の単位が積み直されたら
// 合わないので使わない）。top は当てる・戻すときの操作中の枠の窓の先頭（Vim の矩形と Ex の行の
// 命令は unmoved・#2243）。公開 aggregate（CPP-003）。
struct FormattedUnit
{
    AutosaveId document;
    std::size_t index;
    core::Offset at;
    std::size_t removed_length;
    core::Offset restore;
    UnitPieces pieces;
    PiecesTop top;
};

// 単位の列を、direction の向きの編集が当たる今の本文の上の置き換えとして始まりの順に読み、
// visit(区間, 入れる本文, 編集の後の置き換えの頭) に渡す（visit が偽なら止める・#2243）。本文は
// 写さず、applied（今の本文に効く向きの編集・undo は履歴の単位の removed と inserted を入れ替えた
// 物）の inserted を指す。redo は編集の前の本文の上の区間、undo は編集の後の本文の上の区間
// [始まり + 手前の差の和, + 入れた長さ)。どちらも区間の今の本文は applied.removed の切れ端。
template <class Visit>
void each_unit_piece(const FormattedUnit &unit, const core::Edit &applied,
                     core::HistoryDirection direction, Visit &&visit)
{
    std::size_t removed_before = 0;
    std::size_t added_before = 0;
    unit.pieces.each(
        unit.at,
        [&](core::OffsetRange range, std::size_t length)
        {
            const std::size_t removed = range.end.value - range.begin.value;
            const core::Offset placed{range.begin.value - removed_before + added_before};
            removed_before += removed;
            added_before += length;
            const std::string_view inserted = applied.inserted;
            switch (direction)
            {
            case core::HistoryDirection::redo:
                return visit(range, inserted.substr(placed.value - applied.at.value, length),
                             placed);
            case core::HistoryDirection::undo:
                return visit(core::OffsetRange{placed, core::Offset{placed.value + length}},
                             inserted.substr(range.begin.value - applied.at.value, removed),
                             range.begin);
            }
            std::unreachable();
        });
}

// 下の 3 つの applied は each_unit_piece と同じ今の本文に効く向きの編集。
// 単位の列で at を写す（もう 1 つの枠・core::offset_at_piece の 1 本・位置より後ろは読まない）。
[[nodiscard]] core::Offset unit_offset(const FormattedUnit &unit, const core::Edit &applied,
                                       core::HistoryDirection direction, core::Offset at);

// 単位の列に、消す本文か入れる本文に改行のある編集があるか（行の数を動かす編集・見つけたら止める）。
[[nodiscard]] bool unit_moves_lines(const FormattedUnit &unit, const core::Edit &applied,
                                    core::HistoryDirection direction);

// 単位の列を本文つきの列にする。lines_only なら、消す本文か入れる本文に改行がある編集だけ（マーク
// は改行の無い編集で動かないので、marks_block_adjusted の答えは全部の列と同じ・#2243）。
[[nodiscard]] std::vector<core::VimBlockEdit> unit_pieces(const FormattedUnit &unit,
                                                          const core::Edit &applied,
                                                          core::HistoryDirection direction,
                                                          bool lines_only);
} // namespace nenenib::application
