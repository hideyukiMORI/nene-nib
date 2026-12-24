#pragma once

#include "EmmetFailure.hpp"
#include "EmmetNode.hpp"
#include "EmmetSyntax.hpp"

#include <cstddef>
#include <expected>
#include <string_view>

namespace nenenib::core
{
// 木の深さ（`>` と組 `( )` の入れ子）の上限（ADR 0201 の決定 1）。展開の段と出力は木を再帰で歩くの
// で、深さを上限で止めて呼び出しの積み上げを有界にする。越えた列は too_large。
inline constexpr std::size_t emmet_depth_limit = 64;
// 展開した要素の数の上限（`div*99999` を止める）。回数 `*N` の N もこの値を越えれば too_large。
inline constexpr std::size_t emmet_node_limit = 10000;
// 番号の始まり `$@N` `$@-N` の N の上限（#2321 の段 2e）。上流は JavaScript の数で 2^53
// を越えると桁 が丸まるので、足した番号がそこへ届かない 10^15 未満だけを読み、越えれば too_large。
inline constexpr std::size_t emmet_number_limit = 999'999'999'999'999;

// 省略記法を読んだ木（ADR 0201 の決定 2）。根は名前の無い組で、子が読んだ並び。記法は子 `>`・兄弟
// `+`・上る `^`・回数 `*N`・組 `( )`・`#id`・`.class`・`[attr=value]`・`{text}`・番号 `$`
// とその修飾 `@^-N`・閉じる印 `/`・逃が し `\x`（木には `\x`
// のまま置く・EmmetEscape）。終わりの演算子（`div>`）と閉じない組（`(div`）は
// 上流と同じく許す。読めない列（真偽の印 `[x.]` を含む）は unreadable。属性の値 `{式}` はどの形でも
// 式として読む。syntax が jsx のときだけ、部品の名前 `Foo.Bar`・続けた印 `..a` `##a`・`.{式}`
// `#{式}` を読む（上流の jsx.enabled・#2321 の段 2f）。別名の表の値は html として読む。
[[nodiscard]] std::expected<EmmetNode, EmmetFailure> emmet_parsed(std::string_view abbreviation,
                                                                  EmmetSyntax syntax);
} // namespace nenenib::core
