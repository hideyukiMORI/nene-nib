#pragma once

#include "EmmetSyntax.hpp"
#include "Language.hpp"
#include "LexState.hpp"
#include "MarkupOpenTag.hpp"
#include "MarkupPlace.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace nenenib::core
{
// HTML・XML のタグの読み。Emmet の Tab（emmet_tab_claim）と閉じタグ（closing_tag_for）が共用する
// （#2128 の段 2・ADR 0209 の決定 2・同じ判定を 2 つ作らない）。どれも純関数で、渡した字の外を
// 読まない。

// 最後のタグの頭（`<` の後ろに ASCII の英字か `/`・`\` で逃がした `<` は除く）の位置。無ければ値
// なし。
[[nodiscard]] std::optional<std::size_t> markup_last_tag_head(std::string_view text) noexcept;

// from から引用符（`"` `'`・HTML の引用符に逃がしは無い）を数えて読み、引用符の外の最初の `>` の
// 位置。無ければ text.size() で、quote にはそこで開いている引用符（無ければ `\0`）を置く。
[[nodiscard]] std::size_t markup_tag_end(std::string_view text, std::size_t from,
                                         char &quote) noexcept;

// text の終わりが開きタグの中か（属性の名前と値・行をまたぐタグも）。最後のタグの頭から引用符を
// 数えて読み、引用符の外の `>` に会わずに終われば中（属性の値の中の `>` で止まらない・#2377 の
// レビュー）。頭が `</` でも値を返す（見分けるのは呼び出し元）。
[[nodiscard]] std::optional<MarkupOpenTag> markup_open_tag(std::string_view text) noexcept;

// from から始まるタグの名前の終わり。HTML（と JSX）は空白・`/`・`>` の手前まで（HTML の字句の決ま
// り）、XML は ASCII の英数字・`_` `:` `-` `.` と 0x80 以上の字が続く間。
[[nodiscard]] std::size_t markup_name_end(std::string_view text, std::size_t from,
                                          EmmetSyntax syntax) noexcept;

// 2 つのタグの名前が同じか。HTML は ASCII の大小を畳み、XML と JSX は畳まない。
[[nodiscard]] bool markup_same_name(std::string_view left, std::string_view right,
                                    EmmetSyntax syntax) noexcept;

// HTML の空要素か（HTML Living Standard の 13.1.2 の 13 個・大小を問わない）。表は core のこの
// 1 か所。
[[nodiscard]] bool markup_void_element(std::string_view name) noexcept;

// Vue・Svelte の文書の 1 行（キャレットの行は行頭からキャレットまで）の中の最後の区画のタグ
// （#2321 の段 2f）。`<script` `<style` の開きは embedded、`</script` `</style` の閉じは text
// （名前は大小を問わず、後ろは空白・`>`・`/`・行の終わり）。どれも無ければ値なし。字句器の無い 2 つ
// の言語で、Tab の Emmet がテンプレートの部分だけで広げるのに読む。
[[nodiscard]] std::optional<MarkupPlace> markup_section_mark(std::string_view line) noexcept;

// Vue・Svelte の文書の caret（本文の頭からのバイト）の所。caret の手前で最後の区画のタグ
// （markup_section_mark の印）が embedded なら embedded、閉じかどれも無ければ text。segments は
// 本文順の片（TextBuffer::segments）で、後ろから `<` を探し、`<` ごとに名前の分（最大 16 バイト・
// 次の `<` の手前まで）だけを写す。行も巨大な行も写さず、文書の頭まで遡りの上限を持たない
// （#2321 の段 2f のレビュー）。
[[nodiscard]] MarkupPlace markup_section_place(std::span<const std::string_view> segments,
                                               std::size_t caret);

// 字句器の状態 → 場所。PHP は `?>` の外だけが HTML（中は plain の delimiter `php`・PHP の文字列と
// コメントも中）。HTML と XML の行をまたぐ raw_string は `<script>` `<style>` の中身と CDATA。
[[nodiscard]] MarkupPlace markup_place_of(Language language, const LexState &state) noexcept;

// begin（text の頭の字句の状態）から text を字句器へ通した終わりの場所。text は行の頭から始まり、
// 行をまたいでよい（`\n` で区切り、行の終わりの `\r` は除いて通す）。
[[nodiscard]] MarkupPlace markup_place(Language language, const LexState &begin,
                                       std::string_view text) noexcept;
} // namespace nenenib::core
