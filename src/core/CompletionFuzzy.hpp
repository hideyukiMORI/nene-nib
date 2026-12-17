#pragma once

#include "OffsetRange.hpp"

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 補完の候補のあいまいな照合（#2328・ADR 0200 の 2026-12-17 の追補）。打った字 typed のコード
// ポイントが候補 word の中に順に現れるか（部分列）を見て、当たり方の良さを点にする純関数。
// Ctrl+P の照合の核（SubsequenceScore・貪欲・長さと飛ばした量の点）とは分ける（語の境目を見る点に
// すると Ctrl+P の順が変わる・追補の決定 2）。畳むのは ASCII の A〜Z だけ（ロケールを使わない）。
//
// - 1 字目は語の頭（候補の頭・ASCII の英数字でない ASCII の字の後・小文字か数字の後の大文字）に
//   だけ当てる（1 字で面を溢れさせない・VS Code と同じ）。
// - 点は当てた字ごとの和。字 1・続いた字 8・大小の一致 1・語の頭の種類の点（候補の頭 8・区切りの
//   後 6・CamelCase の頭 6）。続いた字は語の頭 1 つより重い。どの当て方が一番良いかは全部の当て方
//   から選ぶ（貪欲にしない）。
// - typed が空・typed が completion_fuzzy_typed_limit を超える・word が completion_fuzzy_word_limit
//   を超えるコードポイントを持つときは外れ（前方一致は CompletionEntries の側で別に当てる）。

// 照合する打った字の上限（コードポイント）。
inline constexpr std::size_t completion_fuzzy_typed_limit = 32;
// 照合する候補の上限（コードポイント）。
inline constexpr std::size_t completion_fuzzy_word_limit = 128;
// 1 回の絞り込み（打鍵 1 回）で使う表の升（打った字 × 候補の字）の合計の上限（ADR 0200 の
// 2026-12-17 の追補の決定 5）。使い切ったら残りの候補はあいまいには当てない。最悪の形（全部の候補が
// あいまいに当たる）でも約 0.7 ms に収まる値を最適化した probe で決めた。時刻では打ち切らない。
inline constexpr std::size_t completion_fuzzy_cell_budget = 140'000;

// typed を word に当てるときに数える表の升（typed と word のコードポイントの数の積）。上限を超える
// 組も同じく数える（割って外れるまでの歩きの費用も升の上限に入れる）。typed が空か、バイトの前判定
// で外れる（表を作らない）ときは 0。
[[nodiscard]] std::size_t completion_fuzzy_cells(std::string_view typed,
                                                 std::string_view word) noexcept;

// typed が word に当たれば点（大きいほど良い）、外れは値なし。
[[nodiscard]] std::optional<std::size_t> completion_fuzzy_score(std::string_view typed,
                                                                std::string_view word);

// 一番良い当て方で当たった字の word の中のバイト範囲（続いた字は 1 つの範囲に畳む・前から順）。
// 外れは空。同じ点の当て方が複数あれば、最後の字を一番前に置き、前へ戻るときは続いた字を先に、
// 次に一番前の位置を選ぶ（決定的）。
[[nodiscard]] std::vector<OffsetRange> completion_fuzzy_ranges(std::string_view typed,
                                                               std::string_view word);
} // namespace nenenib::core
