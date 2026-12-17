#include "UserSnippetRead.hpp"

#include "CompletionKind.hpp"
#include "CompletionSource.hpp"
#include "JsonParse.hpp"
#include "JsonValue.hpp"
#include "JsoncText.hpp"
#include "LspSnippet.hpp"
#include "UserSnippetLimits.hpp"
#include "Utf8.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr std::string_view json_suffix = ".json";
constexpr std::string_view scoped_suffix = ".code-snippets";
constexpr char ascii_case_gap = 'a' - 'A';

[[nodiscard]] constexpr char lowered(char byte) noexcept
{
    return byte >= 'A' && byte <= 'Z' ? static_cast<char>(byte + ascii_case_gap) : byte;
}

// name が suffix で終わるか（ASCII の大小は問わない）。
[[nodiscard]] bool ends_folded(std::string_view name, std::string_view suffix) noexcept
{
    return name.size() >= suffix.size() &&
           std::ranges::equal(name.substr(name.size() - suffix.size()), suffix,
                              [](char left, char right) { return lowered(left) == right; });
}

[[nodiscard]] std::string lowered_text(std::string_view text)
{
    std::string out(text);
    for (char &byte : out)
    {
        byte = lowered(byte);
    }
    return out;
}

[[nodiscard]] bool blank(char byte) noexcept
{
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

[[nodiscard]] std::string_view trimmed(std::string_view text) noexcept
{
    while (!text.empty() && blank(text.front()))
    {
        text.remove_prefix(1);
    }
    while (!text.empty() && blank(text.back()))
    {
        text.remove_suffix(1);
    }
    return text;
}

// `scope` の欄（`,` 区切りの言語の id）。空の項目は落とす。
[[nodiscard]] std::vector<std::string> scope_languages(std::string_view scope)
{
    std::vector<std::string> languages;
    while (!scope.empty())
    {
        const std::size_t comma = std::min(scope.find(','), scope.size());
        const std::string_view language = trimmed(scope.substr(0, comma));
        if (!language.empty())
        {
            languages.push_back(lowered_text(language));
        }
        scope.remove_prefix(std::min(comma + 1U, scope.size()));
    }
    return languages;
}

// 字か字の配列（prefix・body の形）。配列の中に字でない物があれば値なし。
[[nodiscard]] std::optional<std::vector<std::string>> texts_of(const JsonValue &value)
{
    if (const auto *text = std::get_if<std::string>(&value.value))
    {
        return std::vector<std::string>{*text};
    }
    const auto *array = std::get_if<JsonArray>(&value.value);
    if (array == nullptr)
    {
        return std::nullopt;
    }
    std::vector<std::string> texts;
    texts.reserve(array->size());
    for (const JsonValue &item : *array)
    {
        const auto *text = std::get_if<std::string>(&item.value);
        if (text == nullptr)
        {
            return std::nullopt;
        }
        texts.push_back(*text);
    }
    return texts;
}

[[nodiscard]] std::optional<std::string_view> member_text(const JsonObject &object,
                                                          std::string_view key)
{
    const auto member = json_member(object, key);
    if (!member.has_value())
    {
        return std::nullopt;
    }
    const auto *text = std::get_if<std::string>(&member.value().get().value);
    return text != nullptr ? std::optional<std::string_view>{*text} : std::nullopt;
}

// prefix の欄（空の prefix と上限より長い prefix は落とす）。1 つも無ければ値なし。
[[nodiscard]] std::optional<std::vector<std::string>> prefixes_of(const JsonObject &item)
{
    const auto member = json_member(item, "prefix");
    const auto texts = member.has_value() ? texts_of(member.value().get()) : std::nullopt;
    if (!texts.has_value())
    {
        return std::nullopt;
    }
    std::vector<std::string> prefixes;
    for (const std::string &prefix : texts.value())
    {
        if (!prefix.empty() && prefix.size() <= user_snippet_prefix_bytes)
        {
            prefixes.push_back(prefix);
        }
    }
    return prefixes.empty() ? std::nullopt : std::optional{std::move(prefixes)};
}

// body の欄（配列の行は "\n" で繋ぐ）。無い・型が違う・上限を越えた本文は値なし。
[[nodiscard]] std::optional<std::string> body_of(const JsonObject &item)
{
    const auto member = json_member(item, "body");
    const auto lines = member.has_value() ? texts_of(member.value().get()) : std::nullopt;
    if (!lines.has_value())
    {
        return std::nullopt;
    }
    std::string body;
    for (std::size_t index = 0; index < lines.value().size(); ++index)
    {
        if (index > 0)
        {
            body.push_back('\n');
        }
        body.append(lines.value().at(index));
        if (body.size() > user_snippet_body_bytes)
        {
            return std::nullopt;
        }
    }
    return body;
}

// text の頭から limit バイトまで（code point を割らない・改行より前）。
[[nodiscard]] std::string clipped(std::string_view text, std::size_t limit)
{
    std::string_view head = text.substr(0, std::min(text.find('\n'), text.size()));
    if (head.size() > limit)
    {
        head = head.substr(0, whole_code_points(head.substr(0, limit)));
    }
    return std::string(head);
}

// 1 項目（name は項目の名前・file_languages はファイルが決める言語）。形が違えば値なし。
[[nodiscard]] std::optional<UserSnippet>
snippet_of(std::string_view name, const JsonValue &value,
           const std::optional<std::vector<std::string>> &file_languages)
{
    const auto *item = std::get_if<JsonObject>(&value.value);
    auto prefixes = item != nullptr ? prefixes_of(*item) : std::nullopt;
    auto body = item != nullptr ? body_of(*item) : std::nullopt;
    if (!prefixes.has_value() || !body.has_value())
    {
        return std::nullopt;
    }
    const auto description = member_text(*item, "description");
    UserSnippet snippet{
        .languages =
            file_languages.value_or(scope_languages(member_text(*item, "scope").value_or(""))),
        .prefixes = std::move(prefixes).value(),
        .detail = clipped(
            description.has_value() && !description.value().empty() ? description.value() : name,
            user_snippet_detail_bytes),
        .body = std::move(body).value(),
        .preview = {}};
    snippet.preview = clipped(lsp_snippet(snippet.body).text, user_snippet_preview_bytes);
    return snippet;
}

// ファイル 1 つの読みの途中（book に足し、候補の数 candidates が上限を越える項目に着いたら偽）。
[[nodiscard]] bool read_items(const JsonObject &object, const UserSnippetSource &source,
                              UserSnippetBook &book, std::size_t &candidates)
{
    const std::optional<std::vector<std::string>> file_languages =
        ends_folded(source.name, json_suffix)
            ? std::optional{std::vector<std::string>{
                  lowered_text(source.name.substr(0, source.name.size() - json_suffix.size()))}}
            : std::nullopt;
    std::size_t skipped = 0;
    for (const auto &[name, value] : object)
    {
        auto snippet = snippet_of(name, value, file_languages);
        if (snippet.has_value() &&
            candidates + snippet.value().prefixes.size() > user_snippet_limit)
        {
            book.notices.push_back(
                UserSnippetNotice{UserSnippetProblem::too_many_snippets, source.name, 0});
            return false;
        }
        if (snippet.has_value())
        {
            candidates += snippet.value().prefixes.size();
            book.snippets.push_back(std::move(snippet).value());
        }
        else
        {
            ++skipped;
        }
    }
    if (skipped > 0)
    {
        book.notices.push_back(
            UserSnippetNotice{UserSnippetProblem::skipped_items, source.name, skipped});
    }
    return true;
}

// ファイル 1 つ。上限に着いたら偽（後のファイルを読まない）。
[[nodiscard]] bool read_source(const UserSnippetSource &source, UserSnippetBook &book,
                               std::size_t &candidates)
{
    if (!source.bytes.has_value())
    {
        book.notices.push_back(UserSnippetNotice{source.bytes.error(), source.name, 0});
        return true;
    }
    const auto parsed = parse_json(json_of_jsonc(source.bytes.value()));
    if (!parsed.has_value())
    {
        book.notices.push_back(UserSnippetNotice{UserSnippetProblem::not_json, source.name, 0});
        return true;
    }
    const auto *object = std::get_if<JsonObject>(&parsed.value().value);
    if (object == nullptr)
    {
        book.notices.push_back(UserSnippetNotice{UserSnippetProblem::not_object, source.name, 0});
        return true;
    }
    return read_items(*object, source, book, candidates);
}
} // namespace

bool user_snippet_file(std::string_view name) noexcept
{
    return (name.size() > json_suffix.size() && ends_folded(name, json_suffix)) ||
           ends_folded(name, scoped_suffix);
}

UserSnippetBook user_snippet_book(std::span<const UserSnippetSource> sources)
{
    UserSnippetBook book;
    std::size_t candidates = 0;
    const std::size_t read = std::min(sources.size(), user_snippet_file_limit);
    for (std::size_t index = 0; index < read; ++index)
    {
        if (!read_source(sources[index], book, candidates))
        {
            return book;
        }
    }
    if (sources.size() > read)
    {
        book.notices.push_back(
            UserSnippetNotice{UserSnippetProblem::too_many_files, sources[read].name, 0});
    }
    return book;
}

bool user_snippet_applies(const UserSnippet &snippet, std::string_view language) noexcept
{
    return snippet.languages.empty() ||
           std::ranges::find(snippet.languages, language) != snippet.languages.end();
}

std::vector<UserSnippetOffer> user_snippet_offers(std::span<const UserSnippet> book,
                                                  std::string_view language)
{
    std::vector<UserSnippetOffer> offers;
    for (std::size_t index = 0; index < book.size(); ++index)
    {
        const UserSnippet &snippet = book[index];
        if (!user_snippet_applies(snippet, language))
        {
            continue;
        }
        for (const std::string &prefix : snippet.prefixes)
        {
            // 自分のスニペットの候補は追加の編集を持たない（#2266 の autoimport が隠さない）。
            offers.push_back(UserSnippetOffer{CompletionEntry{prefix,
                                                              snippet.detail,
                                                              prefix,
                                                              snippet.preview,
                                                              std::nullopt,
                                                              CompletionSource::user_snippet,
                                                              std::nullopt,
                                                              {},
                                                              nullptr,
                                                              CompletionKind::snippet,
                                                              {}},
                                              index});
        }
    }
    return offers;
}

std::optional<std::size_t> user_snippet_for_prefix(std::span<const UserSnippet> book,
                                                   std::string_view language,
                                                   std::string_view word) noexcept
{
    for (std::size_t index = 0; index < book.size(); ++index)
    {
        const UserSnippet &snippet = book[index];
        if (user_snippet_applies(snippet, language) &&
            std::ranges::find(snippet.prefixes, word) != snippet.prefixes.end())
        {
            return index;
        }
    }
    return std::nullopt;
}
} // namespace nenenib::core
