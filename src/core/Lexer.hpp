#pragma once

#include "Language.hpp"
#include "LexLine.hpp"
#include "LexState.hpp"

#include <cstddef>
#include <string_view>

namespace nenenib::core
{
// 1 行の字句解析の入口（#815・ADR 0156 の決定 4）。line は改行を含まない 1 行の本文（検証済みの
// UTF-8・CRLF の文書でも `\r` は呼び出し元が除いて渡す）で、in はその行の前の行が渡した状態。
// 字句器を持たない言語では spans が空で out == in。純関数で、割り当ては spans だけ。
[[nodiscard]] LexLine lex_line(Language language, const LexState &in,
                               std::string_view line) noexcept;

// lex_line と同じ状態機械を通して出る状態だけを返す（区間の vector を確保しない）。見えている行の
// 前を遡って状態を求める道（段 2）が使う。lex_line(language, in, line).out と常に等しい。
[[nodiscard]] LexState lex_state(Language language, const LexState &in,
                                 std::string_view line) noexcept;

// 字句器を持つ言語か（段 2・ADR 0156 の決定 14）。持たない言語の frame は lex_line も lex_state も
// 呼ばず、色の区間の状態の cache にも触れない。
[[nodiscard]] bool has_lexer(Language language) noexcept;

// 覚えが無いときの遡りの始まりの状態（#861・ADR 0156 の決定 21）。from_first_line は遡りを
// 文書の 1 行目から読むか。PHP だけが違い、1 行目からなら `?>` の外、途中からなら PHP の中
// （HTML から始まる文書で遡りの届かない下へ跳ぶと、最初の `?>` まで PHP として塗る・限界）。
// ほかの言語はどちらも LexState{}。
[[nodiscard]] LexState lex_start_state(Language language, bool from_first_line) noexcept;

// 覚えが無いときに見えている最初の行の手前へ遡る行数（Vim の c_minlines の型・ADR 0156 の決定 8
// と追補 #827）。言語ごとの表はこの 1 つ。行をまたぐ状態の無い JSON と Ini（dosini・#855）と
// Visual Basic（#2263）は 1、
// フェンスの長い Markdown は 500、C / C++・Python・JavaScript / TypeScript・HTML / XML・CSS・TOML・
// GDScript・gdresource・C#・Rust・Go・PHP・SQL・Lua・PowerShell・shell・CMake（#862）は 200、
// ブロックスカラーの字下げで戻る YAML は 100（#838）、行の続きとヒアドキュメントだけの Dockerfile
// は 50（#860）、plain は 0。
[[nodiscard]] std::size_t syntax_backfill_lines(Language language) noexcept;
} // namespace nenenib::core
