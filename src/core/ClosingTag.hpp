#pragma once

#include "ClosingTagInsert.hpp"
#include "ClosingTagRequest.hpp"
#include "EmmetSyntax.hpp"
#include "Language.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace nenenib::core
{
// `>` の窓の上限（Emmet の Tab の窓と同じ 4,096 バイト・採用案 §5 の速さの 3）。
inline constexpr std::size_t closing_tag_open_limit = 4'096;
// `</` の補いが手前を読む上限（64 KiB・D180 の補いの範囲・採用案 §9 の限界）。
inline constexpr std::size_t closing_tag_scan_limit = 65'536;
// キャレットの後ろを読む上限（「直後に同じ閉じタグが既に在る」の見分け）。
inline constexpr std::size_t closing_tag_after_limit = 256;

// 閉じタグを入れる言語 → タグの形（#2128 の段 2・D180 の (2)）。HTML と PHP は html、XML は xml。
// Markdown とほかの言語は値なし（入れない）。表は core のこの 1 か所。
[[nodiscard]] std::optional<EmmetSyntax> closing_tag_syntax(Language language) noexcept;

// 窓を行の頭に揃える。read はキャレットの手前を上限まで読んだ字で、line_head は read が行の頭（か
// 文書の頭）から始まるか。答えは read の中の窓の頭の位置（line_head なら 0・そうでなければ最初の
// 改行の後ろ）。read に改行が無く行の頭でもなければ値なし（呼び出し元はキャレットの行の頭から読む。
// 巨大でない行は 64 KiB に収まる）。
[[nodiscard]] std::optional<std::size_t> closing_tag_window_head(std::string_view read,
                                                                 bool line_head) noexcept;

// 手前の字だけで決まる安い断り（#2128 の段 3・採用案 §5 の速さ）。偽なら、before で終わる窓の
// closing_tag_for は必ず値なし（窓の頭の字句の状態を求める前に問う）。断るのは `</` でない `/`・
// 開きタグの外の `>`・引用符の中の `>`・閉じタグの頭（`</name>`）・自己終了（`/>`）。真は「入れる
// かもしれない」だけで、決めるのは closing_tag_for。before は closing_tag_for に渡す窓と同じ。
[[nodiscard]] bool closing_tag_possible(std::string_view before) noexcept;

// 打った字とキャレットの周り → 入れる閉じタグ（#2128 の段 2・ADR 0209 の決定 1・D180・D181）。
// `>` で開きタグを打ち終えたら閉じタグ、`</` を打ったら直近の閉じていない
// タグの名前を補う。入れないのは次のとき（キャレットの後ろに字が在っても入れる・D181 の 3）:
// - 対象外の言語・場所を見分けられない窓
// - コメント・`<script>` `<style>` の中身・PHP のコードの中・属性の値の引用符の中
// - 空要素（HTML）・自己終了・閉じタグ・宣言と処理命令
// - 直後に同じ閉じタグが既に在る・`</` で閉じていないタグが窓の中に無い
// 時刻・OS・スレッド・ロケールに触れない。
[[nodiscard]] std::optional<ClosingTagInsert> closing_tag_for(const ClosingTagRequest &request);
} // namespace nenenib::core
