#pragma once

#include "UserSnippet.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetOffer.hpp"
#include "UserSnippetSource.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace nenenib::core
{
// 自分で登録するスニペットの読みと引き（ADR 0205 の決定 3〜8）。どれも OS に触れない純関数で、
// ファイルを読むのは adapter、ここはバイト列から先だけを決める。

// フォルダの中の名前 name がスニペットのファイルか（`<言語>.json` と `*.code-snippets`・拡張子の
// ASCII の大小は問わない・`.json` は前に 1 文字以上の名前が要る）。
[[nodiscard]] bool user_snippet_file(std::string_view name) noexcept;

// 名前の順に並んだファイルを読む。JSONC（json_of_jsonc）→ parse_json の 1 本で読み、読めない
// ファイルはそのファイルだけを飛ばして知らせを 1 つ置く。`<言語>.json` の項目はその言語（名前の
// ASCII を小文字にした物）だけ、`.code-snippets` の項目は `scope`（`,` 区切り）の言語だけ（無ければ
// 全部の言語・言語は ASCII を小文字にする）に効く。読む欄は prefix・body・description・scope で、
// ほかは読み飛ばす。上限（UserSnippetLimits.hpp・面の候補の数は prefix ごとに数える）を越えた分は
// 読まずに知らせる。
[[nodiscard]] UserSnippetBook user_snippet_book(std::span<const UserSnippetSource> sources);

// 言語 language（core::lsp_language_id の名前）の文書に効くか。
[[nodiscard]] bool user_snippet_applies(const UserSnippet &snippet,
                                        std::string_view language) noexcept;

// 言語 language の文書の面に並べる候補（読んだ順・prefix ごとに 1 つ）。候補の入れる字は下見
// （preview）で、本文を写さない（確定は位置から body を引く・#2264 のレビュー M1）。
[[nodiscard]] std::vector<UserSnippetOffer> user_snippet_offers(std::span<const UserSnippet> book,
                                                                std::string_view language);

// 言語 language の文書で、語 word とぴったり同じ prefix を持つ最初のスニペットの位置（prefix ＋
// Tab の展開・大小を区別する）。無ければ値なし。
[[nodiscard]] std::optional<std::size_t> user_snippet_for_prefix(std::span<const UserSnippet> book,
                                                                 std::string_view language,
                                                                 std::string_view word) noexcept;
} // namespace nenenib::core
