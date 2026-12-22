#include "EmmetTab.hpp"

#include "EmmetExtract.hpp"
#include "EmmetSnippets.hpp"
#include "EmmetTags.hpp"
#include "MarkupPlace.hpp"
#include "MarkupTagScan.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::core
{
namespace
{
[[nodiscard]] constexpr bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

// JavaScript の正規表現の `\w`（`[A-Za-z0-9_]`）。
[[nodiscard]] constexpr bool is_word(char letter) noexcept
{
    return is_letter(letter) || (letter >= '0' && letter <= '9') || letter == '_';
}

// JavaScript の正規表現の `\s` のうち ASCII の分（遡る字はバイト列なので ASCII だけを見る）。
[[nodiscard]] constexpr bool is_blank(char letter) noexcept
{
    return letter == ' ' || letter == '\t' || letter == '\n' || letter == '\r' || letter == '\f' ||
           letter == '\v';
}

[[nodiscard]] constexpr bool is_operator(char letter) noexcept
{
    return letter == '>' || letter == '+' || letter == '*' || letter == '^';
}

[[nodiscard]] bool contains(std::string_view text, char letter) noexcept
{
    return text.find(letter) != std::string_view::npos;
}

// `/\{[^\}\{]*[\(\)]+[^\}\{]*\}(?:[>\+\*\^]|$)/`（`{}` の文の中の括弧の後に演算子か終わり）。
[[nodiscard]] bool parens_in_text(std::string_view abbreviation) noexcept
{
    for (std::size_t open = abbreviation.find('{'); open != std::string_view::npos;
         open = abbreviation.find('{', open + 1))
    {
        const std::size_t close = abbreviation.find_first_of("{}", open + 1);
        if (close == std::string_view::npos || abbreviation[close] != '}')
        {
            continue;
        }
        const std::string_view inside = abbreviation.substr(open + 1, close - open - 1);
        if ((contains(inside, '(') || contains(inside, ')')) &&
            (close + 1 == abbreviation.size() || is_operator(abbreviation[close + 1])))
        {
            return true;
        }
    }
    return false;
}

// `/\(.*\)[>\+\*\^]/` と `/[>\+\*\^]\(.*\)/`（組の前か後ろに演算子）。
[[nodiscard]] bool grouped(std::string_view abbreviation) noexcept
{
    const std::size_t open = abbreviation.find('(');
    for (std::size_t close = abbreviation.find(')'); close != std::string_view::npos;
         close = abbreviation.find(')', close + 1))
    {
        if (open < close && close + 1 < abbreviation.size() && is_operator(abbreviation[close + 1]))
        {
            return true;
        }
    }
    for (std::size_t at = 0; at + 1 < abbreviation.size(); ++at)
    {
        if (is_operator(abbreviation[at]) && abbreviation[at + 1] == '(' &&
            abbreviation.find(')', at + 2) != std::string_view::npos)
        {
            return true;
        }
    }
    return false;
}

// open の `[` から `/\[[^\[\]\(\)]+=".*"\]/` が当たるか。
[[nodiscard]] bool quoted_at(std::string_view abbreviation, std::size_t open) noexcept
{
    for (std::size_t at = open + 2;
         at < abbreviation.size() && !contains("[]()", abbreviation[at - 1]); ++at)
    {
        if (abbreviation[at] == '=' && abbreviation.substr(at + 1).starts_with('"') &&
            abbreviation.find("\"]", at + 2) != std::string_view::npos)
        {
            return true;
        }
    }
    return false;
}

// `/\[[^\[\]\(\)]+=".*"\]/`（`span[onclick="alert();"]` の形の属性）。
[[nodiscard]] bool quoted_attribute(std::string_view abbreviation) noexcept
{
    for (std::size_t open = abbreviation.find('['); open != std::string_view::npos;
         open = abbreviation.find('[', open + 1))
    {
        if (quoted_at(abbreviation, open))
        {
            return true;
        }
    }
    return false;
}

// 括弧が文の中でも組でもない（`(foo)`・括弧の 4 つの正規表現のどれにも当たらない）。
[[nodiscard]] bool stray_parens(std::string_view abbreviation) noexcept
{
    return (contains(abbreviation, '(') || contains(abbreviation, ')')) &&
           !parens_in_text(abbreviation) && !grouped(abbreviation) &&
           !quoted_attribute(abbreviation);
}

// テンプレートの記法の頭（`/^{%|{#|{{/` の写し・#2366 の実装のまま `{#` `{{` は途中でも断る）。
[[nodiscard]] bool templated(std::string_view abbreviation) noexcept
{
    return abbreviation.starts_with("{%") || abbreviation.find("{#") != std::string_view::npos ||
           abbreviation.find("{{") != std::string_view::npos;
}

// vscode-emmet-helper の `isAbbreviationValid` の HTML と XML と JSX の枝（JSX は頭の `{`
// を許さず、
// `{%` `{#` `{{` の断りを通らない・`jsxAbbreviationStartRegex`）。
[[nodiscard]] bool abbreviation_valid(std::string_view abbreviation, EmmetSyntax syntax) noexcept
{
    if (abbreviation.empty())
    {
        return false;
    }
    if (abbreviation.front() == '!')
    {
        return abbreviation.find_first_not_of('!') == std::string_view::npos;
    }
    const bool jsx = syntax == EmmetSyntax::jsx;
    if (stray_parens(abbreviation) || (!jsx && templated(abbreviation)))
    {
        return false;
    }
    const char first = abbreviation.front();
    return (is_letter(first) || contains(jsx ? ",!([#." : ",!([#.{", first)) &&
           std::ranges::any_of(abbreviation, [](char letter)
                               { return is_letter(letter) || letter == ',' || letter == '.'; });
}

// 遡りで 2 字を組で飛ばすか（`<?` `< ` と `\` で逃がした `<` `>`）。letter は今の字、previous は
// その手前の字。
[[nodiscard]] constexpr bool skipped_pair(char letter, char previous) noexcept
{
    return ((letter == '?' || is_blank(letter)) && previous == '<') ||
           ((letter == '<' || letter == '>') && previous == '\\');
}

// 遡りの 1 歩（at の手前の 1 字を読む）。値なしは遡りを続ける、値は広げるか。
[[nodiscard]] std::optional<bool> backtracked(std::string_view text, std::size_t &at,
                                              bool &found_space) noexcept
{
    --at;
    const char letter = text[at];
    const char previous = at > 0 ? text[at - 1] : '\0';
    if (!found_space && is_blank(letter))
    {
        found_space = true;
        return std::nullopt;
    }
    if (skipped_pair(letter, previous))
    {
        --at;
        return std::nullopt;
    }
    if (letter == '>' && previous != '=')
    {
        return true;
    }
    return letter == '<' ? std::optional{!found_space} : std::nullopt;
}

// JSX・TSX で、遡って `<` にも `>` にも当たらない所（JavaScript のコードと読む所・`const x =
// foo|`） を広げるか（#2321 の段 2f・hide の確認待ちで仮に案 B）。案
// B（false）は広げず、タグの終わりの `>` の後ろ（`return <ul>li*3|`）だけで広げる。案 A（VS Code
// のまま）はここを true にするだけで、遡りの 線のほかの所は変わらない。
constexpr bool jsx_expands_without_angle = false;

// 遡って `<` にも `>` にも当たらなかったときの答え（VS Code は広げる）。
[[nodiscard]] constexpr bool open_location_valid(EmmetSyntax syntax) noexcept
{
    return syntax != EmmetSyntax::jsx || jsx_expands_without_angle;
}

// `isValidLocationForEmmetAbbreviation` の HTML の枝の遡り。text は省略記法の手前の字で、最後の
// `<` か `>`（`\` で逃がしたもの・`<?`・`=>` を除く）まで遡り、`<` の前に空白があればタグの中。
[[nodiscard]] bool location_valid(std::string_view text, EmmetSyntax syntax) noexcept
{
    text = text.substr(text.size() - std::min(text.size(), emmet_tab_backtrack_limit));
    if (std::ranges::all_of(text, is_blank))
    {
        return open_location_valid(syntax);
    }
    // `<?php` `<?xml` の `<?` の直後（処理命令の名前）と開きタグの中は広げない（#2366 の決め
    // 1・6）。開きタグの中は閉じタグと共用の読み（VS Code はキャレットが開きタグの終わりと閉じタグ
    // の始まりの間に無ければ断る。Nib は引用符を数えて読み、属性の値の中の `>` で止まらない）。
    if (text.back() == '<' || text.ends_with("<?") || markup_open_tag(text).has_value())
    {
        return false;
    }
    bool found_space = false;
    std::size_t at = text.size();
    while (at > 0)
    {
        const auto decided = backtracked(text, at, found_space);
        if (decided.has_value())
        {
            return decided.value();
        }
    }
    return open_location_valid(syntax);
}

// 省略記法の切り出し。HTML の `<name` は `<` から置き換える（VS Code の `<(\w+)$`）。
[[nodiscard]] std::optional<EmmetTabClaim> claimed_span(std::string_view before, EmmetSyntax syntax)
{
    std::size_t word = before.size();
    while (word > 0 && is_word(before[word - 1]))
    {
        --word;
    }
    if (syntax == EmmetSyntax::html && word > 0 && word < before.size() && before[word - 1] == '<')
    {
        return EmmetTabClaim{word - 1, word};
    }
    const auto start = emmet_abbreviation_start(before);
    if (!start.has_value())
    {
        return std::nullopt;
    }
    return EmmetTabClaim{start.value(), start.value()};
}

// 厳しい線の「ただの名前」（記号を含まない記法）。HTML は要素の名前・Emmet の別名・`-` を含む名前
// （カスタム要素）だけ、XML は名前を問わないが `>` の直後（`<name>value|`）は広げない。JSX は HTML
// の 名前に、大文字で始まる部品の名前（`MyCard`）を足す。
[[nodiscard]] bool strict_html_name(std::string_view name) noexcept
{
    return emmet_html_element(name) || emmet_snippet(name).has_value() || contains(name, '-');
}

[[nodiscard]] bool strict_name(std::string_view name, EmmetSyntax syntax, bool after_tag) noexcept
{
    switch (syntax)
    {
    case EmmetSyntax::html:
        return strict_html_name(name);
    case EmmetSyntax::jsx:
        return (name.front() >= 'A' && name.front() <= 'Z') || strict_html_name(name);
    case EmmetSyntax::xml:
        return !after_tag;
    }
    std::unreachable();
}

// 設計の文書の §2 の「Tab で広げる条件」の 2・3・5・6（1 は controller・4 は展開）。
[[nodiscard]] bool strict_claims(const EmmetTabRequest &request, const EmmetTabClaim &claim)
{
    const std::string_view before = request.before;
    if (!(request.after.empty() || contains(" \t\r<", request.after.front())))
    {
        return false;
    }
    const bool after_tag = claim.replaced > 0 && before[claim.replaced - 1] == '>';
    const bool line_first = request.line_head && before.find_first_not_of(" \t") == claim.replaced;
    if (!after_tag && !line_first)
    {
        return false;
    }
    // 記号で終わる形（名前の無いクラスや
    // id・続きの無い演算子）は文の句点と見分けられないので広げない （`<p>Thanks.|`・#2366 の決め
    // 2）。
    const std::string_view abbreviation = before.substr(claim.abbreviation);
    if (contains(".#>+^*@([{", abbreviation.back()))
    {
        return false;
    }
    return emmet_symbolic(abbreviation) || strict_name(abbreviation, request.syntax, after_tag);
}
} // namespace

std::optional<EmmetTabClaim> emmet_tab_claim(const EmmetTabRequest &request)
{
    const std::string_view before = request.before;
    if (before.empty() || before.back() == ' ' || before.back() == '\t' ||
        request.place != MarkupPlace::text)
    {
        return std::nullopt;
    }
    const auto claim = claimed_span(before, request.syntax);
    if (!claim.has_value() || (claim.value().replaced == 0 && !request.line_head) ||
        !abbreviation_valid(before.substr(claim.value().abbreviation), request.syntax))
    {
        return std::nullopt;
    }
    std::string backtrack{request.earlier};
    backtrack.append(before.substr(0, claim.value().replaced));
    if (!location_valid(backtrack, request.syntax) ||
        (request.strict && !strict_claims(request, claim.value())))
    {
        return std::nullopt;
    }
    return claim;
}

bool emmet_symbolic(std::string_view abbreviation) noexcept
{
    return abbreviation.find_first_of(">+^*().#[]{}$@!") != std::string_view::npos;
}
} // namespace nenenib::core
