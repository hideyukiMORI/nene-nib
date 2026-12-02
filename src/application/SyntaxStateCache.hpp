#pragma once

#include "AutosaveId.hpp"
#include "BracketAnchors.hpp"
#include "Language.hpp"
#include "LexState.hpp"
#include "LineNumber.hpp"

#include <optional>

namespace nenenib::application
{
// 枠ごとの構文の状態の覚え（#816・ADR 0156 の決定 9 と追補 #827）。文書（tab）を言語 language で
// 走らせたとき、行 line の行頭に入る字句の状態が state。controller が枠ごとに 1 つ持ち、
// (tab, language) が同じで line が見えている最初の行の手前 4,096 行以内なら、遡りの代わりにここ
// から続ける。改訂番号は鍵に入れない: 編集の 1 か所（replace・undo・redo）が、編集の始まりの行が
// line より前なら捨てる（line 以降の編集は line の行頭の状態を変えない）。EditorState には入れない
// （値型で写しが多い）。どのメンバーも単独で妥当な値なので公開 aggregate。
// brackets は括弧の色分け（ADR 0193 の決定 11 と 2026-12-01 の追補・#2093）の、line の行頭の
// 錨からの深さ。色分けがオンの歩きだけが数えて置き、オフの歩きでは値なし（オンの frame は値なし
// の覚えから続けず遡り直す）。深さも line より前の行だけで決まるので、捨てる所は state と同じ
// 1 か所。構文の色が無い文書（plain・`:syntax off`）を色分けのために歩いた覚えは language が
// plain（state は LexState{}）。line_walk_begin の鍵では、brackets に値があれば括弧を数える。
struct SyntaxStateCache
{
    AutosaveId tab;
    core::Language language;
    core::LineNumber line;
    core::LexState state;
    std::optional<BracketAnchors> brackets = std::nullopt;
};
} // namespace nenenib::application
