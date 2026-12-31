#pragma once

#include "CaretAffinity.hpp"
#include "Diagnostic.hpp"
#include "DiagnosticsCount.hpp"
#include "DiagnosticsOrigin.hpp"
#include "DisplayForm.hpp"
#include "DisplayInquiry.hpp"
#include "DisplayInquiryCause.hpp"
#include "Document.hpp"
#include "DocumentView.hpp"
#include "EditHistory.hpp"
#include "Language.hpp"
#include "LineNumber.hpp"
#include "PreviewTableScrolls.hpp"
#include "Selection.hpp"
#include "SharedDiagnostics.hpp"
#include "TextBuffer.hpp"
#include "VimCount.hpp"
#include "VimEndOfLine.hpp"
#include "VimMarks.hpp"
#include "VimWantedColumn.hpp"
#include "WordTable.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace nenenib::application
{
// 脇に置いたタブの文書の束（ADR 0056 の決定 1）。アクティブな文書は EditorState が欄のまま持ち、
// 切り替えるときだけ欄をこの束にして置く。置いた後は変えないので、状態の写しは束を指す参照だけを
// 写す。view は置くときに 1 回だけ作るタブの表示値（題名・未保存の印）で、frame は並べるだけ。
// どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct DocumentState
{
    core::TextBuffer text;
    core::Selection selection;
    core::EditHistory history;
    Document document;
    core::LineNumber first_visible;
    std::optional<core::VimWantedColumn> wanted_column;
    std::optional<core::VimCount> scroll_lines;
    DocumentView view;
    std::size_t first_row = 0;
    float horizontal = 0;
    core::CaretAffinity affinity = core::CaretAffinity::leading;
    // 表示形式（ADR 0140 の決定 2・3）。文書ごとの値で、設定にもタブの一覧にも入れない。
    core::DisplayForm display = core::DisplayForm::text;
    // 開いたときの問いの段階（決定 2）。文書ごとに 1 回だけ判定する。
    DisplayInquiry inquiry = DisplayInquiry::unjudged;
    // Vim のマーク（ADR 0152 の決定 2）。文書の値で、まだ読んでいない文書・新しいタブは開いた時点
    // の値（前の位置だけ 1 行目・#962）。
    core::VimMarks marks{};
    // 文書の言語（ADR 0154 の決定 1）。表示形式と同じく文書ごとの値で、設定にもタブの一覧にも
    // 入れない。束を作る所がパスから引き（language_of）、`:set filetype=` の上書きは束に乗って
    // タブの切り替えに付いていく。
    core::Language language = core::Language::plain;
    // 構文の色の入れ切り（ADR 0156 の追補・#829）。言語と同じく文書ごとの値で、設定にもタブの一覧
    // にも入れない。開いた文書・まだ読んでいない文書を読んだ束・新しいタブは true。
    bool syntax_enabled = true;
    // 言語サーバーの診断（ADR 0161 の決定 2・3）。文書の値で、脇に置いても保つ。diagnostics
    // は本文の 位置で、編集でずらすのは controller の編集の 1 本（replace・undo・redo）だけ。
    // diagnostics_version は置いた診断が届いたときの版、diagnostics_count は上限で打ち切ったか
    // （件数に `+` を付ける・決定 2）。開いた文書・新しいタブは空。列は不変の値を指す参照で、束を
    // 写しても文は写さない（#1939 のレビュー R3）。
    SharedDiagnostics diagnostics{};
    std::uint64_t diagnostics_version = 0;
    core::DiagnosticsCount diagnostics_count = core::DiagnosticsCount::complete;
    // 診断の出どころ（#2443）。列と一緒に置き、言語サーバーの診断は nibrc の文書に置かない。
    DiagnosticsOrigin diagnostics_origin = DiagnosticsOrigin::language_server;
    // Vim の eol に当たる旗（ADR 0188 の決定 1）。空は「まだ決めていない」で、読んだ文書の束は空の
    // まま置き、広げるとき（開いたとき）に本文から決める。置いた束は今の値を持つ。
    std::optional<VimEndOfLine> vim_eol = std::nullopt;
    // INSERT の補完の語の表（ADR 0169 の決定 1）。文書の値で、脇に置いても保つ（他のタブの語の和は
    // 読み込み済みの束のこの表から引く）。空は「作っていない」で、まだ補完を使っていない文書・
    // 1 MiB 超の文書・大きな編集で捨てた後。作るのはアクティブな文書で補完を使ったときだけ。
    std::optional<core::WordTable> words = std::nullopt;
    // プレビューの表の横の送りの量（#1883・施主決定 D107）。文書の値で、脇に置いても保ち、タブを
    // 替えて戻ったら残る。開いた文書・新しいタブは空。
    PreviewTableScrolls table_scrolls{};
    // 答えを待つ格子表示の問いが何から立ったか（ADR 0202 の追補 8・#2554）。問いの段階と同じく
    // 文書の値で、脇に置いても保つ。
    DisplayInquiryCause inquiry_cause = DisplayInquiryCause::opening;
};
} // namespace nenenib::application
