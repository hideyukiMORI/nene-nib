// 契約 --user-snippets の core の側（#2264・ADR 0205 の決定 3〜8）。JSONC の前処理（性質: 長さは
// 同じ・コメントと末尾の `,` を足した本文も同じ値に読める・文字列の中は 1 バイトも変えない）、
// VS Code の形式の読み（欄・言語の振り分け・壊れたファイル・上限）、変数の値つきの文法、面の候補と
// prefix の引き。OS に触れない。
#include "CompletionSource.hpp"
#include "JsonParse.hpp"
#include "JsonValue.hpp"
#include "JsonWrite.hpp"
#include "JsoncText.hpp"
#include "LspSnippet.hpp"
#include "Scopes.hpp"
#include "SnippetVariable.hpp"
#include "TestSupport.hpp"
#include "UserSnippet.hpp"
#include "UserSnippetBook.hpp"
#include "UserSnippetLimits.hpp"
#include "UserSnippetOffer.hpp"
#include "UserSnippetProblem.hpp"
#include "UserSnippetRead.hpp"
#include "UserSnippetSource.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::tests
{
namespace
{
namespace core = nenenib::core;
using core::UserSnippetProblem;

[[nodiscard]] core::UserSnippetSource source(std::string name, std::string bytes)
{
    return core::UserSnippetSource{std::move(name), std::move(bytes)};
}

[[nodiscard]] core::UserSnippetBook book_of(std::vector<core::UserSnippetSource> sources)
{
    return core::user_snippet_book(sources);
}

// 決まった種の線形合同の列（乱数の port を使わない試験の中の値の列・ARC-007 に触れない）。
class Sequence final
{
  public:
    explicit Sequence(std::uint32_t seed) : state_(seed) {}
    [[nodiscard]] std::uint32_t next(std::uint32_t bound)
    {
        state_ = (state_ * 1664525U) + 1013904223U;
        return (state_ >> 8U) % bound;
    }

  private:
    std::uint32_t state_;
};

// 字の候補（JSON の文字列の中でコメントや `,` に見える物を混ぜる）。
constexpr std::string_view tricky_strings[] = {
    "//", "/*", "*/", ",}", ",]", "a // b", "x /* y */ z", "\\\"//\"", "{\"k\":1,}", "end,"};

[[nodiscard]] core::JsonValue random_value(Sequence &sequence, std::size_t depth);

[[nodiscard]] core::JsonValue random_array(Sequence &sequence, std::size_t depth)
{
    core::JsonArray array;
    for (std::uint32_t index = sequence.next(4); index > 0; --index)
    {
        array.push_back(random_value(sequence, depth + 1));
    }
    return core::JsonValue{std::move(array)};
}

[[nodiscard]] core::JsonValue random_object(Sequence &sequence, std::size_t depth)
{
    core::JsonObject object;
    for (std::uint32_t index = sequence.next(4); index > 0; --index)
    {
        object.emplace_back(std::string(tricky_strings[sequence.next(10)]),
                            random_value(sequence, depth + 1));
    }
    return core::JsonValue{std::move(object)};
}

[[nodiscard]] core::JsonValue random_value(Sequence &sequence, std::size_t depth)
{
    switch (depth > 2 ? sequence.next(3) : sequence.next(5))
    {
    case 0:
        return core::JsonValue{std::string(tricky_strings[sequence.next(10)])};
    case 1:
        return core::JsonValue{sequence.next(2) == 0};
    case 2:
        return core::JsonValue{core::JsonNull{}};
    case 3:
        return random_array(sequence, depth);
    default:
        return random_object(sequence, depth);
    }
}

// 文字列の中の 1 バイト（`\` の次の 1 バイトも一緒に）を写し、次の位置と文字列が続くかを返す。
[[nodiscard]] std::size_t copied_in_string(std::string_view json, std::size_t index,
                                           std::string &out, bool &in_string)
{
    const char byte = json[index];
    out.push_back(byte);
    if (byte == '\\' && index + 1 < json.size())
    {
        out.push_back(json[index + 1]);
        return index + 2;
    }
    in_string = byte != '"';
    return index + 1;
}

// 字の外の 1 バイトの前に末尾の `,` を、後ろにコメントを足すことがある。
void decorated(char byte, std::string &out, Sequence &sequence)
{
    const bool closing = byte == ']' || byte == '}';
    const bool empty = !out.empty() && (out.back() == '[' || out.back() == '{');
    if (closing && !empty && sequence.next(2) == 0)
    {
        out += ",/* trailing, */\n";
    }
    out.push_back(byte);
    if ((byte == ',' || byte == '[' || byte == '{' || byte == ':') && sequence.next(2) == 0)
    {
        out += sequence.next(2) == 0 ? " // note, \"quoted\" }\n" : " /* a\n b */ ";
    }
}

// JSON の本文に、字の外の `,` `[` `{` `:` の後ろへコメントを、`]` `}` の前に末尾の `,` を足す。
[[nodiscard]] std::string commented(std::string_view json, Sequence &sequence)
{
    std::string out;
    bool in_string = false;
    std::size_t index = 0;
    while (index < json.size())
    {
        if (in_string)
        {
            index = copied_in_string(json, index, out, in_string);
            continue;
        }
        decorated(json[index], out, sequence);
        in_string = json[index] == '"';
        ++index;
    }
    return out;
}

void verify_jsonc_property()
{
    bool same_length = true;
    bool plain_kept = true;
    bool comments_read = true;
    for (std::uint32_t seed = 1; seed <= 300; ++seed)
    {
        Sequence sequence(seed);
        const core::JsonValue value = random_value(sequence, 0);
        const std::string json = core::write_json(value);
        plain_kept = plain_kept && core::json_of_jsonc(json) == json;
        const std::string jsonc = commented(json, sequence);
        const std::string cleaned = core::json_of_jsonc(jsonc);
        same_length = same_length && cleaned.size() == jsonc.size();
        const auto parsed = core::parse_json(cleaned);
        comments_read = comments_read && parsed.has_value() && parsed.value() == value;
    }
    expect(plain_kept, "JSON without comments passes through byte for byte");
    expect(same_length, "the cleaned text keeps the length of the JSONC text");
    expect(comments_read, "comments and trailing commas read as the same value");
    expect(core::json_of_jsonc("\xEF\xBB\xBF{}") == "   {}",
           "a leading byte order mark is blanked");
    expect(core::json_of_jsonc("{\"a\":\"x\" /* open") == "{\"a\":\"x\" /* open",
           "an unclosed block comment is left for the parser to refuse");
    expect(core::json_of_jsonc("[1,// c\r\n]") == "[1     \r\n]",
           "a line comment ends before CR and the trailing comma goes");
}

// VS Code の文書の例（`<言語>.json` と `.code-snippets` の `scope`）。
void verify_reading()
{
    const auto book = book_of({source("Python.json", R"j({
  // comment
  "Print to console": {
    "prefix": "log",
    "body": ["print('$1')", "$2"],
    "description": "Log output to console",
  },
  "If": { "prefix": ["if", "", "iff"], "body": "if ${1:cond}:\n\t$0" },
})j"),
                               source("all.code-snippets", R"j({
  "Mine": { "prefix": "me", "body": "${TM_FILENAME_BASE}", "scope": "python, javascript ," },
  "Any": { "prefix": "any", "body": "x", "include": ["*.py"] }
})j")});
    expect(book.notices.empty() && book.snippets.size() == 4, "four snippets read with no notice");
    const auto &log = book.snippets.at(0);
    expect(log.languages == std::vector<std::string>{"python"} &&
               log.prefixes == std::vector<std::string>{"log"} &&
               log.detail == "Log output to console" && log.body == "print('$1')\n$2" &&
               log.preview == "print('')",
           "a language file reads prefix, body lines, description and the lowered language");
    const auto &branch = book.snippets.at(1);
    expect(branch.prefixes == std::vector<std::string>{"if", "iff"} && branch.detail == "If",
           "empty prefixes are dropped and the name stands in for a missing description");
    expect(book.snippets.at(2).languages == std::vector<std::string>{"python", "javascript"} &&
               book.snippets.at(3).languages.empty(),
           "scope lists the languages and no scope means every language");
    const auto offers = core::user_snippet_offers(book.snippets, "python");
    expect(offers.size() == 5 && offers.at(1).entry.label == "if" && offers.at(2).snippet == 1 &&
               offers.at(0).entry.source == core::CompletionSource::user_snippet &&
               offers.at(0).entry.insert == "print('')" &&
               !offers.at(0).entry.snippet_stops.has_value() &&
               core::user_snippet_offers(book.snippets, "javascript").size() == 2,
           "offers go one per prefix for the snippets that apply to the language");
    expect(core::user_snippet_for_prefix(book.snippets, "python", "iff") == 1U &&
               !core::user_snippet_for_prefix(book.snippets, "plaintext", "log").has_value() &&
               !core::user_snippet_for_prefix(book.snippets, "python", "LOG").has_value() &&
               core::user_snippet_for_prefix(book.snippets, "plaintext", "any") == 3U,
           "the prefix lookup is exact, case sensitive and language aware");
    expect(core::user_snippet_file("python.json") && core::user_snippet_file("A.CODE-SNIPPETS") &&
               !core::user_snippet_file(".json") && !core::user_snippet_file("notes.txt"),
           "only language files and code-snippets files are snippet files");
}

// 壊れたファイルはそのファイルだけを飛ばし、ほかのファイルを読む。
void verify_broken_files()
{
    std::vector<core::UserSnippetSource> sources;
    sources.push_back(source("a.json", "{\"x\": {\"prefix\": \"a\", \"body\": \"A\"}}"));
    sources.push_back(source("b.json", "{\"x\": "));
    sources.push_back(source("c.json", "[1]"));
    sources.push_back(
        core::UserSnippetSource{"d.json", std::unexpected(UserSnippetProblem::too_large)});
    sources.push_back(
        source("e.json", R"j({"ok": {"prefix": "e", "body": "E"}, "no body": {"prefix": "n"},
      "bad": {"prefix": 1, "body": "x"}, "not object": 3})j"));
    sources.push_back(source("f.json", "{\"x\": {\"prefix\": \"f\", \"body\": \"\xFF\"}}"));
    const auto book = book_of(sources);
    expect(book.snippets.size() == 2 && book.snippets.at(1).prefixes.front() == "e",
           "the readable files and items are kept");
    expect(book.notices.size() == 5 && book.notices.at(0).problem == UserSnippetProblem::not_json &&
               book.notices.at(0).file == "b.json" &&
               book.notices.at(1).problem == UserSnippetProblem::not_object &&
               book.notices.at(2).problem == UserSnippetProblem::too_large &&
               book.notices.at(3).problem == UserSnippetProblem::skipped_items &&
               book.notices.at(3).count == 3 && book.notices.at(4).file == "f.json",
           "each broken file gives one named notice in order");
}

// 手作りの悪いファイル（本文 60 KiB・prefix 多数・長い prefix と説明）でも、読んだ後に持つ字と
// 面の候補の字は上限で抑えられる（#2264 のレビュー M1）。上限は prefix ごとに数える。
void verify_candidate_bound()
{
    std::string prefixes = "\"" + std::string(core::user_snippet_prefix_bytes + 1U, 'L') + "\"";
    for (std::size_t index = 0; index < 5000; ++index)
    {
        prefixes += ",\"p" + std::to_string(index) + "\"";
    }
    const std::string body(60U << 10U, 'b');
    const std::string description(4096, 'd');
    const auto book = book_of(
        {source("bad.code-snippets", "{\"one\": {\"prefix\": [" + prefixes + "], \"body\": \"" +
                                         body + "\", \"description\": \"" + description +
                                         "\"},"
                                         "\"two\": {\"prefix\": [\"a\", \"b\"], \"body\": \"" +
                                         body + "\"}}")});
    expect(book.snippets.empty() && book.notices.size() == 1 &&
               book.notices.front().problem == UserSnippetProblem::too_many_snippets,
           "an item whose prefixes pass the candidate limit is not read");
    std::string fitting = "\"" + std::string(core::user_snippet_prefix_bytes + 1U, 'L') + "\"";
    for (std::size_t index = 0; index < core::user_snippet_limit; ++index)
    {
        fitting += ",\"p" + std::to_string(index) + "\"";
    }
    const auto full = book_of({source(
        "full.code-snippets", "{\"one\": {\"prefix\": [" + fitting + "], \"body\": \"" + body +
                                  "\", \"description\": \"" + description + "\"}}")});
    std::size_t held = 0;
    for (const core::UserSnippet &snippet : full.snippets)
    {
        held += snippet.body.size() + snippet.preview.size() + snippet.detail.size();
        for (const std::string &prefix : snippet.prefixes)
        {
            held += prefix.size();
        }
    }
    std::size_t offered = 0;
    const auto offers = core::user_snippet_offers(full.snippets, "python");
    for (const core::UserSnippetOffer &offer : offers)
    {
        offered += offer.entry.label.size() + offer.entry.detail.size() +
                   offer.entry.filter.size() + offer.entry.insert.size();
    }
    const std::size_t per_candidate = (2U * core::user_snippet_prefix_bytes) +
                                      core::user_snippet_detail_bytes +
                                      core::user_snippet_preview_bytes;
    expect(full.snippets.size() == 1 && full.snippets.front().prefixes.size() == 2048 &&
               full.snippets.front().detail.size() == core::user_snippet_detail_bytes &&
               held <= core::user_snippet_file_bytes,
           "a long prefix is dropped, the description is cut and what is held stays in the file "
           "size");
    expect(offers.size() == core::user_snippet_limit &&
               offered <= core::user_snippet_limit * per_candidate,
           "the panel candidates copy no body and stay in the candidate limit");
}

void verify_limits()
{
    std::vector<core::UserSnippetSource> files;
    for (std::size_t index = 0; index <= core::user_snippet_file_limit; ++index)
    {
        files.push_back(source("f" + std::to_string(index) + ".json", "{}"));
    }
    const auto many_files = book_of(files);
    expect(many_files.notices.size() == 1 &&
               many_files.notices.front().problem == UserSnippetProblem::too_many_files &&
               many_files.notices.front().file == "f64.json",
           "the file after the limit is named and not read");
    std::string items = "{";
    for (std::size_t index = 0; index <= core::user_snippet_limit; ++index)
    {
        items += (index > 0 ? "," : "") + std::string("\"s") + std::to_string(index) +
                 "\": {\"prefix\": \"p\", \"body\": \"b\"}";
    }
    items += "}";
    const auto many =
        book_of({source("many.json", items),
                 source("next.json", "{\"x\": {\"prefix\": \"q\", \"body\": \"b\"}}")});
    expect(many.snippets.size() == core::user_snippet_limit && many.notices.size() == 1 &&
               many.notices.front().problem == UserSnippetProblem::too_many_snippets &&
               many.notices.front().file == "many.json",
           "the snippets past the limit are not read and later files are not read");
    const std::string big(core::user_snippet_body_bytes + 1U, 'x');
    const auto large =
        book_of({source("big.json", "{\"x\": {\"prefix\": \"p\", \"body\": [\"" + big + "\"]}}")});
    expect(large.snippets.empty() && large.notices.size() == 1 &&
               large.notices.front().problem == UserSnippetProblem::skipped_items,
           "a body over the limit skips the item");
    verify_candidate_bound();
}

// 欄の形の細部: scope の空白（Tab・改行・CR）と空の項目・prefix の無い項目・字でない prefix の
// 要素・空の prefix だけ・字でない説明と空の説明。
void verify_field_shapes()
{
    const auto book = book_of({source("shapes.code-snippets", R"j({
  "Spaced": {"prefix": "a", "body": "A", "scope": "\tpython\r\n, \t ,JavaScript\n,"},
  "NoPrefix": {"body": "B"},
  "MixedPrefix": {"prefix": ["c", 1], "body": "C"},
  "EmptyPrefix": {"prefix": [""], "body": "D"},
  "NumberDescription": {"prefix": "e", "body": "E", "description": 5},
  "EmptyDescription": {"prefix": "f", "body": "F", "description": ""}
})j")});
    expect(book.snippets.size() == 3 &&
               book.snippets.at(0).languages ==
                   std::vector<std::string>{"python", "javascript"},
           "scope entries are trimmed of tab, newline and CR, lowered, and blank ones are dropped");
    expect(book.notices.size() == 1 && book.notices.front().count == 3,
           "an item without a prefix, with a non-text prefix or with only empty prefixes is skipped");
    expect(book.snippets.at(1).detail == "NumberDescription" &&
               book.snippets.at(2).detail == "EmptyDescription",
           "a description that is not text or is empty gives way to the name");
}

void verify_variables()
{
    const std::vector<core::SnippetVariable> values{{"TM_FILENAME", "a$b}.py"},
                                                    {"TM_SELECTED_TEXT", ""}};
    const auto read = core::lsp_snippet("[$TM_FILENAME|${TM_FILENAME}|${TM_FILENAME:${1:x}}|"
                                        "${TM_SELECTED_TEXT:keep}|$UNKNOWN|${2:y}]",
                                        values);
    expect(read.text == "[a$b}.py|a$b}.py|a$b}.py|keep||y]",
           "known variables take their value as plain text and empty ones keep the default");
    expect(read.stops.size() == 2 && read.stops.at(0).number == 2 &&
               read.stops.at(0).begin == read.text.size() - 2U,
           "a stop inside a replaced default goes and the others stay in place");
    expect(core::lsp_snippet("${TM_FILENAME:${1:x}}", {}).text == "x" &&
               core::lsp_snippet("${TM_FILENAME:${1:x}}").stops.size() == 2,
           "without values the grammar reads as before");
}
} // namespace

void verify_user_snippet_reading()
{
    verify_jsonc_property();
    verify_reading();
    verify_broken_files();
    verify_limits();
    verify_field_shapes();
    verify_variables();
}
} // namespace nenenib::tests
