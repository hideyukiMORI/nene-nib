#include "LexVisualBasic.hpp"

#include "LexCursor.hpp"
#include "LexScan.hpp"
#include "LexState.hpp"
#include "SyntaxRole.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace nenenib::core
{
namespace
{
// 字句の関数。読み始めの位置を受けて、読み終えた次の位置を返す（必ず進む）。
using LexHandler = std::size_t (*)(LexCursor &, std::size_t);

// 表は小文字で ASCII の順に並べ、大小を畳んで binary_search で引く（SQL・PowerShell と同じ形）。
// 予約語は VB.NET の予約語と、VBA / VB6・VBScript の予約語（`Wend` `GoSub` `Eqv` `Imp`）の和。
// 文脈で決まる語は、普通の名前に色が付きにくい `Async` `Await` `Iterator` `Yield` `From`
// `Preserve` `Until` だけを入れ、`Where` `Group` `Order` `By` `Join` `Into` `Key` `Text` `Binary`
// `Compare` `Explicit` `Strict` `Infer` `Off` `Out` `Type` `Empty` `Ansi` `Unicode` `Auto`
// `Custom` `Attribute` `Open` `Close` `Print` `Input` などは入れない。型は type、変換の関数は
// 呼び出しでなくても function、`True` `False` `Nothing` `Null` は constant。表どうしは重ならない。
constexpr std::array<std::string_view, 122> vb_keywords{"addhandler",
                                                        "addressof",
                                                        "alias",
                                                        "and",
                                                        "andalso",
                                                        "as",
                                                        "async",
                                                        "await",
                                                        "byref",
                                                        "byval",
                                                        "call",
                                                        "case",
                                                        "catch",
                                                        "class",
                                                        "const",
                                                        "continue",
                                                        "declare",
                                                        "default",
                                                        "delegate",
                                                        "dim",
                                                        "do",
                                                        "each",
                                                        "else",
                                                        "elseif",
                                                        "end",
                                                        "endif",
                                                        "enum",
                                                        "eqv",
                                                        "erase",
                                                        "error",
                                                        "event",
                                                        "exit",
                                                        "finally",
                                                        "for",
                                                        "friend",
                                                        "from",
                                                        "function",
                                                        "get",
                                                        "gettype",
                                                        "getxmlnamespace",
                                                        "global",
                                                        "gosub",
                                                        "goto",
                                                        "handles",
                                                        "if",
                                                        "imp",
                                                        "implements",
                                                        "imports",
                                                        "in",
                                                        "inherits",
                                                        "interface",
                                                        "is",
                                                        "isnot",
                                                        "iterator",
                                                        "let",
                                                        "lib",
                                                        "like",
                                                        "loop",
                                                        "me",
                                                        "mod",
                                                        "module",
                                                        "mustinherit",
                                                        "mustoverride",
                                                        "mybase",
                                                        "myclass",
                                                        "nameof",
                                                        "namespace",
                                                        "narrowing",
                                                        "new",
                                                        "next",
                                                        "not",
                                                        "notinheritable",
                                                        "notoverridable",
                                                        "of",
                                                        "on",
                                                        "operator",
                                                        "option",
                                                        "optional",
                                                        "or",
                                                        "orelse",
                                                        "overloads",
                                                        "overridable",
                                                        "overrides",
                                                        "paramarray",
                                                        "partial",
                                                        "preserve",
                                                        "private",
                                                        "property",
                                                        "protected",
                                                        "public",
                                                        "raiseevent",
                                                        "readonly",
                                                        "redim",
                                                        "removehandler",
                                                        "resume",
                                                        "return",
                                                        "select",
                                                        "set",
                                                        "shadows",
                                                        "shared",
                                                        "static",
                                                        "step",
                                                        "stop",
                                                        "structure",
                                                        "sub",
                                                        "synclock",
                                                        "then",
                                                        "throw",
                                                        "to",
                                                        "try",
                                                        "typeof",
                                                        "until",
                                                        "using",
                                                        "wend",
                                                        "when",
                                                        "while",
                                                        "widening",
                                                        "with",
                                                        "withevents",
                                                        "writeonly",
                                                        "xor",
                                                        "yield"};
constexpr std::array<std::string_view, 20> vb_types{
    "boolean", "byte",   "char",     "currency", "date",   "decimal", "double",
    "integer", "long",   "longlong", "longptr",  "object", "sbyte",   "short",
    "single",  "string", "uinteger", "ulong",    "ushort", "variant"};
constexpr std::array<std::string_view, 23> vb_functions{
    "cbool", "cbyte",   "cchar",   "ccur",    "cdate",  "cdbl",       "cdec",   "cint",
    "clng",  "clnglng", "clngptr", "cobj",    "csbyte", "cshort",     "csng",   "cstr",
    "ctype", "cuint",   "culng",   "cushort", "cvar",   "directcast", "trycast"};
constexpr std::array<std::string_view, 4> vb_constants{"false", "nothing", "null", "true"};
// `#` の直後の前処理の語（`#End If` `#End Region` の 2 語目は語の表で引く）。
constexpr std::array<std::string_view, 10> vb_directives{
    "const", "disable",          "else",           "elseif", "enable",
    "end",   "externalchecksum", "externalsource", "if",     "region"};
static_assert(std::ranges::is_sorted(vb_keywords));
static_assert(std::ranges::is_sorted(vb_types));
static_assert(std::ranges::is_sorted(vb_functions));
static_assert(std::ranges::is_sorted(vb_constants));
static_assert(std::ranges::is_sorted(vb_directives));

constexpr std::string_view operator_characters = "+-*/\\^&=<>(),.:;{}?";
// 数の末尾と語の末尾に付く型の印（`1%` `&HFF&` `1#`）。
constexpr std::string_view type_characters = "%&@!#";
// `&H` `&O` `&B` の後ろの数の末尾の型の印（長い方から）。
constexpr std::array<std::string_view, 6> based_suffixes{"us", "ui", "ul", "s", "i", "l"};
constexpr std::string_view hex_digits = "0123456789abcdefABCDEF";
constexpr std::string_view octal_digits = "01234567";
constexpr std::string_view binary_digits = "01";
// 日付のリテラル `#…#` の中に置ける文字（AM / PM の文字を含む）。
constexpr std::string_view date_characters = "0123456789 \t/-:AaPpMm";
constexpr std::string_view date_separators = "/-:";
// 全角の空白（U+3000）。識別子に含めず区切りにする。
constexpr std::string_view ideographic_space = "\xE3\x80\x80";
// 角括弧の名前の閉じを探す上限（行ごとの走査が二乗にならないように）。
constexpr std::size_t bracket_reach = 255U;

[[nodiscard]] constexpr bool is_blank(char value) noexcept
{
    return value == ' ' || value == '\t';
}

[[nodiscard]] constexpr bool is_wide(char value) noexcept
{
    return static_cast<unsigned char>(value) >= 0x80U;
}

[[nodiscard]] constexpr bool starts_ideographic_space(std::string_view line,
                                                      std::size_t at) noexcept
{
    return line.substr(at).starts_with(ideographic_space);
}

// at から識別子の文字と 0x80 以上のバイトが続く終わり（`コマンド0_Click` `開始Date` を 1 つの
// 名前に読む）。全角の空白で切る。
[[nodiscard]] constexpr std::size_t name_end(std::string_view line, std::size_t at) noexcept
{
    while (at < line.size() && (lex_is_word(line[at]) || is_wide(line[at])) &&
           !starts_ideographic_space(line, at))
    {
        ++at;
    }
    return at;
}

// at から手前の空白を戻った位置。
[[nodiscard]] constexpr std::size_t before_blanks(std::string_view line, std::size_t at) noexcept
{
    while (at > 0U && lex_is_space(line[at - 1U]))
    {
        --at;
    }
    return at;
}

// at が文の頭か。前が空白だけで行頭か `:`（文の区切り）に届く。
[[nodiscard]] constexpr bool at_statement_head(std::string_view line, std::size_t at) noexcept
{
    const std::size_t before = before_blanks(line, at);
    return before == 0U || line[before - 1U] == ':';
}

// at の語がメンバー（`.` か `!` の直後）か。
[[nodiscard]] constexpr bool is_member(std::string_view line, std::size_t at) noexcept
{
    return at > 0U && (line[at - 1U] == '.' || line[at - 1U] == '!');
}

// at の直後に型の印が 1 つあり、その後ろが語の文字と `"` でなければ、印の後ろの位置。
[[nodiscard]] constexpr std::size_t after_type_character(std::string_view line,
                                                         std::size_t at) noexcept
{
    const bool marked = at < line.size() && type_characters.contains(line[at]);
    const char next = lex_next_of(line, at);
    return marked && !lex_is_word(next) && next != '"' ? at + 1U : at;
}

// ---- コメントと文字列 ----

std::size_t lex_comment(LexCursor &cursor, std::size_t at)
{
    const std::size_t end = cursor.line().size();
    cursor.mark(at, end, SyntaxRole::comment);
    return end;
}

// from から `"…"` の閉じを探し、閉じの直後を返す。`""` は閉じない。閉じなければ lex_unclosed。
[[nodiscard]] constexpr std::size_t string_close(std::string_view line, std::size_t from) noexcept
{
    for (std::size_t at = line.find('"', from); at != lex_unclosed; at = line.find('"', at + 2U))
    {
        if (lex_next_of(line, at) != '"')
        {
            return at + 1U;
        }
    }
    return lex_unclosed;
}

// `"…"` を from から塗る（at は文字列の始まり）。閉じなければ行末まで。閉じの直後の `c` `C`
// （文字のリテラル）も含める。
std::size_t mark_string(LexCursor &cursor, std::size_t at, std::size_t from)
{
    const std::string_view line = cursor.line();
    const std::size_t close = string_close(line, from);
    if (close == lex_unclosed)
    {
        cursor.mark(at, line.size(), SyntaxRole::string);
        return line.size();
    }
    const bool character = close < line.size() && (line[close] | '\x20') == 'c' &&
                           !lex_is_word(lex_next_of(line, close));
    const std::size_t end = character ? close + 1U : close;
    cursor.mark(at, end, SyntaxRole::string);
    return end;
}

std::size_t lex_string(LexCursor &cursor, std::size_t at)
{
    return mark_string(cursor, at, at + 1U);
}

// `$"…"` は `$` から string。ほかの `$`（型の印 `Left$`）は区間なし。
std::size_t lex_dollar(LexCursor &cursor, std::size_t at)
{
    return lex_next_of(cursor.line(), at) == '"' ? mark_string(cursor, at, at + 2U) : at + 1U;
}

// ---- `#` ----

// at の `#` から始まる日付のリテラルの終わり（閉じの `#` の直後）。中が日付の形でなければ nullopt。
[[nodiscard]] constexpr std::optional<std::size_t> date_end(std::string_view line,
                                                            std::size_t at) noexcept
{
    const std::size_t close = line.find('#', at + 1U);
    if (close == lex_unclosed)
    {
        return std::nullopt;
    }
    const std::string_view inside = line.substr(at + 1U, close - at - 1U);
    const auto first = std::ranges::find_if_not(inside, is_blank);
    const bool shaped =
        first != inside.end() && lex_is_digit(*first) &&
        std::ranges::all_of(inside, [](char value) { return date_characters.contains(value); }) &&
        std::ranges::any_of(inside, [](char value) { return date_separators.contains(value); });
    return shaped ? std::optional{close + 1U} : std::nullopt;
}

std::size_t lex_hash(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    const std::optional<std::size_t> date = date_end(line, at);
    if (date.has_value())
    {
        cursor.mark(at, date.value(), SyntaxRole::number);
        return date.value();
    }
    const std::size_t end = lex_word_end(line, at + 1U);
    if (end > at + 1U && at_statement_head(line, at) &&
        lex_folded_in<vb_directives>(line.substr(at + 1U, end - at - 1U)))
    {
        cursor.mark(at, end, SyntaxRole::keyword);
        return end;
    }
    return at + 1U;
}

// `[Class]` `[Order Date]` の角括弧の名前（区間なし・中の語を表で引かない）。中は識別子の文字・
// 空白・Tab・0x80 以上のバイトで、閉じの `]` を探すのは bracket_reach バイトまで（`[[[…` の行も
// 線形）。閉じが無ければ `[` だけを飛ばす。
std::size_t skip_bracket_name(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    const std::size_t limit = std::min(line.size(), at + 1U + bracket_reach);
    for (std::size_t end = at + 1U; end < limit; ++end)
    {
        const char value = line[end];
        if (value == ']')
        {
            return end + 1U;
        }
        if (!lex_is_word(value) && !is_blank(value) && !is_wide(value))
        {
            break;
        }
    }
    return at + 1U;
}

// ---- 数 ----

// digits が `&H` `&O` `&B` の後ろの桁と `_` だけで、桁を 1 つ以上含むか（末尾の型の印を除いて・
// 先頭の `_` は VB 15.5 の区切り `&H_FF`）。
[[nodiscard]] constexpr bool based_digits(std::string_view run, std::string_view digits) noexcept
{
    const auto suffix = std::ranges::find_if(
        based_suffixes,
        [run](std::string_view mark)
        {
            return run.size() > mark.size() &&
                   lex_folded_equal(run.substr(run.size() - mark.size()), mark);
        });
    const std::string_view body =
        suffix == based_suffixes.end() ? run : run.substr(0U, run.size() - suffix->size());
    return std::ranges::any_of(body, [digits](char value) { return digits.contains(value); }) &&
           std::ranges::all_of(body, [digits](char value)
                               { return value == '_' || digits.contains(value); });
}

// at の `&` から始まる `&H` `&O` `&B` の数の終わり（型の印まで）。数でなければ nullopt。
[[nodiscard]] constexpr std::optional<std::size_t> based_end(std::string_view line,
                                                             std::size_t at) noexcept
{
    const char base = static_cast<char>(lex_next_of(line, at) | '\x20');
    const std::string_view digits = base == 'h'   ? hex_digits
                                    : base == 'o' ? octal_digits
                                    : base == 'b' ? binary_digits
                                                  : std::string_view{};
    if (digits.empty())
    {
        return std::nullopt;
    }
    const std::size_t end = lex_word_end(line, at + 2U);
    return based_digits(line.substr(at + 2U, end - at - 2U), digits)
               ? std::optional{after_type_character(line, end)}
               : std::nullopt;
}

[[nodiscard]] constexpr bool starts_fraction(std::string_view line, std::size_t at) noexcept
{
    const bool joined =
        at > 0U && (lex_is_word(line[at - 1U]) || line[at - 1U] == ')' || line[at - 1U] == ']');
    return line[at] == '.' && !joined && lex_is_digit(lex_next_of(line, at));
}

// 数の途中の 1 バイトが数を続けるか。識別子の文字（指数の `E` と型の印 `UL` `D` `F`）、直後が桁の
// `.`、`E` の直後の符号。
[[nodiscard]] constexpr bool continues_number(std::string_view line, std::size_t at) noexcept
{
    const char value = line[at];
    if (lex_is_word(value))
    {
        return true;
    }
    if (value == '.')
    {
        return lex_is_digit(lex_next_of(line, at));
    }
    return (value == '+' || value == '-') && (line[at - 1U] | '\x20') == 'e';
}

std::size_t lex_number(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    std::size_t end = at + 1U;
    while (end < line.size() && continues_number(line, end))
    {
        ++end;
    }
    end = after_type_character(line, end);
    cursor.mark(at, end, SyntaxRole::number);
    return end;
}

// ---- 演算子 ----

[[nodiscard]] constexpr bool starts_based(std::string_view line, std::size_t at) noexcept
{
    return line[at] == '&' && based_end(line, at).has_value();
}

// 演算子の連なりを続けるか。`&H` の数と `.5` で切る。
[[nodiscard]] constexpr bool continues_operator(std::string_view line, std::size_t at) noexcept
{
    return operator_characters.contains(line[at]) && !starts_based(line, at) &&
           !starts_fraction(line, at);
}

std::size_t lex_operators(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    if (starts_fraction(line, at))
    {
        return lex_number(cursor, at);
    }
    const std::optional<std::size_t> based = line[at] == '&' ? based_end(line, at) : std::nullopt;
    if (based.has_value())
    {
        cursor.mark(at, based.value(), SyntaxRole::number);
        return based.value();
    }
    std::size_t end = at + 1U;
    while (end < line.size() && continues_operator(line, end))
    {
        ++end;
    }
    cursor.mark(at, end, SyntaxRole::operators);
    return end;
}

// ---- 語 ----

// 定数・予約語・型・関数の表の順に大小を畳んで引く。
[[nodiscard]] std::optional<SyntaxRole> word_role(std::string_view word) noexcept
{
    if (lex_folded_in<vb_constants>(word))
    {
        return SyntaxRole::constant;
    }
    if (lex_folded_in<vb_keywords>(word))
    {
        return SyntaxRole::keyword;
    }
    if (lex_folded_in<vb_types>(word))
    {
        return SyntaxRole::type;
    }
    return lex_folded_in<vb_functions>(word) ? std::optional{SyntaxRole::function} : std::nullopt;
}

// `REM` を当てる位置か。文の頭と、`Then` `Else` の直後と、行頭の行番号（数字だけの語）の直後。
// 戻るのは手前の空白と 1 語だけ（どの空白と語も、その直後の字句から 1 回しか戻らない）。
[[nodiscard]] constexpr bool at_remark_head(std::string_view line, std::size_t at) noexcept
{
    const std::size_t before = before_blanks(line, at);
    if (before == 0U || line[before - 1U] == ':')
    {
        return true;
    }
    std::size_t start = before;
    while (start > 0U && lex_is_word(line[start - 1U]))
    {
        --start;
    }
    const std::string_view word = line.substr(start, before - start);
    if (word.empty() || (start > 0U && (is_wide(line[start - 1U]) || is_member(line, start))))
    {
        return false;
    }
    const bool numbered =
        std::ranges::all_of(word, lex_is_digit) && before_blanks(line, start) == 0U;
    return numbered || lex_folded_equal(word, "then") || lex_folded_equal(word, "else");
}

// `REM`（後ろが空白か Tab か全角の空白か行末）で、当てる位置か。
[[nodiscard]] constexpr bool starts_remark(std::string_view line, std::size_t at,
                                           std::size_t end) noexcept
{
    const bool spaced =
        end == line.size() || is_blank(line[end]) || starts_ideographic_space(line, end);
    return lex_folded_equal(line.substr(at, end - at), "rem") && spaced && at_remark_head(line, at);
}

std::size_t lex_word(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    const std::size_t end = name_end(line, at);
    if (is_member(line, at) || std::ranges::any_of(line.substr(at, end - at), is_wide))
    {
        return end;
    }
    if (starts_remark(line, at, end))
    {
        return lex_comment(cursor, at);
    }
    const std::optional<SyntaxRole> role = word_role(line.substr(at, end - at));
    if (role.has_value())
    {
        cursor.mark(at, end, role.value());
    }
    return end;
}

std::size_t skip_character(LexCursor & /*cursor*/, std::size_t at)
{
    return at + 1U;
}

// 0x80 以上のバイトから始まる名前（区間なし）。全角の空白は 3 バイトの区切り。
std::size_t lex_wide_name(LexCursor &cursor, std::size_t at)
{
    const std::string_view line = cursor.line();
    return starts_ideographic_space(line, at) ? at + ideographic_space.size() : name_end(line, at);
}

[[nodiscard]] constexpr LexHandler marked_handler(char value) noexcept
{
    constexpr std::array<std::pair<char, LexHandler>, 5> marks{{{'\'', lex_comment},
                                                                {'"', lex_string},
                                                                {'$', lex_dollar},
                                                                {'#', lex_hash},
                                                                {'[', skip_bracket_name}}};
    for (const auto &[mark, handler] : marks)
    {
        if (value == mark)
        {
            return handler;
        }
    }
    return operator_characters.contains(value) ? lex_operators : skip_character;
}

[[nodiscard]] constexpr LexHandler handler_of(char value) noexcept
{
    if (lex_is_digit(value))
    {
        return lex_number;
    }
    if (is_wide(value))
    {
        return lex_wide_name;
    }
    return lex_is_word(value) ? lex_word : marked_handler(value);
}

// バイト → 字句の関数の表（ADR 0156 の決定 6）。空白・`%` `@` `!` は skip_character、0x80 以上は
// lex_wide_name。
constexpr auto handlers = []
{
    std::array<LexHandler, 256> table{};
    for (std::size_t index = 0; index < table.size(); ++index)
    {
        table.at(index) = handler_of(static_cast<char>(index));
    }
    return table;
}();
} // namespace

void lex_visual_basic(LexCursor &cursor, const LexState & /*in*/)
{
    const std::string_view line = cursor.line();
    for (std::size_t at = 0U; at < line.size();)
    {
        at = handlers.at(static_cast<unsigned char>(line[at]))(cursor, at);
    }
}
} // namespace nenenib::core
