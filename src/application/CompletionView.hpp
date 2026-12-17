#pragma once

#include "Column.hpp"
#include "CompletionNoteText.hpp"
#include "CompletionRowView.hpp"
#include "TextPosition.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace nenenib::application
{
// 補完の面の表示値（ADR 0169 の決定 4・ADR 0190 の決定 5）。面が見えている間だけ frame に載る。
// session は面の通し番号（ui は番号が変わったときに面の左端を決め直す）、rows は見えている行
// （最大 core::completion_face_rows・1 行以上）、selected は rows の中の選んでいる行、first は
// rows の先頭の候補の位置、total は今の接頭辞に当たる候補の数、detailed
// は当たっている候補のどれかに 補足があること（面の幅を打鍵ごとに変えない）。置き場は ui
// がキャレットの矩形から core::completion_face_layout で決める。origin_column は語の頭（面の
// origin・ trigger の面では trigger の字の直後）のキャレットの行の桁（1 始まり・ui
// が面の左端に使う・#2268）。note は選んでいる行の説明の欄の字の列（#2337・候補が持つ物を参照で
// 渡し、frame ごとに写さない・選んでいる行が無いか、行が説明を持たなければ nullptr）。
struct CompletionView
{
    std::uint64_t session;
    std::vector<CompletionRowView> rows;
    std::size_t selected;
    std::size_t first;
    std::size_t total;
    bool detailed;
    core::Column origin_column;
    std::shared_ptr<const core::CompletionNoteText> note;
};
} // namespace nenenib::application
