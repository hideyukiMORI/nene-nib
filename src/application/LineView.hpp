#pragma once

#include "BracketDepthMark.hpp"
#include "ColorSpan.hpp"
#include "ComposedLine.hpp"
#include "DiagnosticSpan.hpp"
#include "DisplayLine.hpp"
#include "IndentGuides.hpp"
#include "LineInvisibles.hpp"
#include "LineNumber.hpp"
#include "LineWindow.hpp"
#include "MotionLabel.hpp"
#include "SelectionSpan.hpp"
#include "TabStop.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::application
{
// 見えている 1 行の表示値（ARC-011）。UI はこれを写すだけで本文には触らない。
// matches は検索の当たりの面、current_match はそのうちキャレットを含む 1 つ（ADR 0037 の
// 決定 4）。桁は選択と同じ LineSpanEvaluation::span で作る（ADR 0095）。全角・Tab・CRLFでも
// 選択と同じ位置に出る。
// display は描画用の行（ADR 0040 の決定 2）。制御文字を `^X`、書式用文字を `<xxxx>` に置き換えた
// 文字列と桁の対応表で、UI は layout をこれで作る。selection / matches
// の桁は本文（text）の桁のまま。
struct LineView
{
    core::LineNumber number;
    std::string text;
    core::DisplayLine display;
    core::SelectionSpan selection;
    std::vector<core::SelectionSpan> matches;
    std::optional<core::SelectionSpan> current_match;
    std::optional<ComposedLine> composed{};
    std::int64_t screen_row = 0;
    std::size_t screen_rows = 1;
    // 巨大な行の窓（ADR 0139）。
    LineWindow window{};
    // この行の文字組みの原点の、本文の欄の左端からのずれ（物理画素・横の送りを引いた値）。
    // 折り返す設定の普通の行は 0、それ以外は窓の x と横の送りから決まる（ADR 0139 の決定 5）。
    float left = 0;
    // この行を持つ本文の Tab の幅（TextBuffer::tab_stop・#2463）。文字組みの問いに写す。
    core::TabStop tab_stop = core::TabStop::standard();
    // 構文の色の区間（ADR 0156 の決定 7）。桁は matches と同じ本文の桁で、昇順で重ならない。
    // 字句器を持たない言語・巨大な行の窓では空。IME の差し込み行（composed）は、差し込みの後ろの
    // 区間を差し込んだ code point の数だけずらしてあり、差し込みの範囲には区間が無い（#839）。
    std::vector<core::ColorSpan> colors{};
    // 診断の下線の区間（ADR 0161 の決定 4）。桁は colors と同じ本文の桁で、昇順で重ならない（重なる
    // 所は重い方だけ）。文書に診断が無い・巨大な行の窓では空。IME の差し込み行は colors と同じく
    // 差し込みの後ろをずらし、差し込みの範囲には区間が無い。
    std::vector<core::DiagnosticSpan> diagnostics{};
    // matchparen の相手の括弧（ADR 0164 の決定 4）。桁は current_match と同じ本文の
    // 桁で、renderer は同じ枠で描く。操作中の枠でキャレットの括弧の相手が載る行だけ。
    std::optional<core::SelectionSpan> bracket{};
    // イージーモーションの印（ADR 0163 の決定 6）。桁は colors と同じ本文の桁で、印が出ている間の
    // 見えている行だけ（mark_labels）。renderer は字形の後に accent の地で描く（M4）。
    std::vector<core::MotionLabel> labels{};
    // インデントガイド（ADR 0193 の決定 1・9）。`features=indentguides` がオフの
    // frame・巨大な行の窓・ IME の差し込み行・格子では値なし（オフでは作らない・決定 6）。
    std::optional<IndentGuides> indent_guides{};
    // 不可視文字（ADR 0193 の決定 1・10）。`features=list` がオフの frame・巨大な行の窓・IME の
    // 差し込み行・格子では値なし（オフでは作らない・決定 6）。
    std::optional<LineInvisibles> invisibles{};
    // 括弧の色分け（ADR 0193 の決定 1・11・#2093）。桁は colors と同じ本文の桁で昇順。文字列と
    // コメントの区間の外の括弧ごとに虹の色の段（深さ）を持つ。`features=bracketcolors` がオフの
    // frame・巨大な行の窓・IME の差し込み行・格子では空（オフでは作らない・決定 6・14）。
    std::vector<core::BracketDepthMark> bracket_depths{};
};

[[nodiscard]] inline std::string_view presented_text(const LineView &line) noexcept
{
    return line.composed.has_value() ? std::string_view(line.composed.value().text)
                                     : std::string_view(line.display.text);
}
} // namespace nenenib::application
