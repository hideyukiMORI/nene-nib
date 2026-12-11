#pragma once

#include <string>
#include <string_view>

namespace nenenib::core
{
// コメントつきの JSON（JSONC・VS Code のスニペットのファイルの形）を RFC 8259 の JSON にする純関数
// （ADR 0205 の決定 3）。読むのは core::parse_json の 1 本のままで、ここはその前の写しだけ。
// - `//` から行の終わりまでと `/* … */` を同じ長さの空白にする（中の改行は残す）。
// - 閉じる `}` `]` の前に（空白とコメントだけを挟んで）ある末尾の `,` を空白にする。
// - 先頭の UTF-8 の BOM（EF BB BF）を 3 つの空白にする。
// 文字列の中（`\` の後ろの 1 文字を含む）は 1 バイトも変えない。閉じていない `/*` と文字列は
// そのまま残し、parse_json が断る。出力の長さは入力と同じ（失敗の位置が入力と同じ所を指す）。
[[nodiscard]] std::string json_of_jsonc(std::string_view text);
} // namespace nenenib::core
