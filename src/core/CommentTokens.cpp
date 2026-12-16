#include "CommentTokens.hpp"

#include <array>
#include <cstddef>
#include <utility>

namespace nenenib::core
{
namespace
{
constexpr CommentTokens no_comment{};
constexpr CommentTokens slashes{"//", "", ""};
constexpr CommentTokens hash{"#", "", ""};
constexpr CommentTokens dashes{"--", "", ""};
constexpr CommentTokens semicolon{";", "", ""};
constexpr CommentTokens markup{"", "<!--", "-->"};
constexpr CommentTokens stars{"", "/*", "*/"};

// 記号の表（ADR 0165 の追補 A1）。行は言語の名前と記号の組で、Language の宣言の順に並べる。行を
// 足し忘れても、順を入れ替えても下の static_assert が落ちる（大きさだけでは黙って「記号なし」に
// なるので、行ごとに言語を照らす）。
using CommentRow = std::pair<Language, CommentTokens>;

constexpr std::array<CommentRow, 43> comment_table{{
    {Language::plain, no_comment},
    {Language::markdown, markup},
    {Language::html, markup},
    {Language::c, slashes},
    {Language::cpp, slashes},
    {Language::python, hash},
    {Language::json, no_comment},
    {Language::javascript, slashes},
    {Language::typescript, slashes},
    {Language::yaml, hash},
    {Language::toml, hash},
    {Language::xml, markup},
    {Language::css, stars},
    {Language::powershell, hash},
    {Language::shell, hash},
    {Language::cmake, hash},
    {Language::gdscript, hash},
    {Language::dosini, semicolon},
    {Language::gdresource, semicolon},
    {Language::cs, slashes},
    {Language::rust, slashes},
    {Language::go, slashes},
    {Language::php, slashes},
    {Language::sql, dashes},
    {Language::lua, dashes},
    {Language::dockerfile, hash},
    {Language::java, slashes},
    {Language::kotlin, slashes},
    {Language::dart, slashes},
    {Language::zig, slashes},
    {Language::terraform, hash},
    {Language::make, hash},
    {Language::batch, CommentTokens{"REM", "", ""}},
    {Language::ruby, hash},
    {Language::swift, slashes},
    {Language::scala, slashes},
    {Language::haskell, dashes},
    {Language::elixir, hash},
    {Language::r, hash},
    {Language::perl, hash},
    {Language::vue, markup},
    {Language::svelte, markup},
    {Language::visual_basic, CommentTokens{"'", "", ""}},
}};

[[nodiscard]] consteval bool rows_in_order() noexcept
{
    for (std::size_t index = 0; index < comment_table.size(); ++index)
    {
        if (static_cast<std::size_t>(std::to_underlying(comment_table.at(index).first)) != index)
        {
            return false;
        }
    }
    return true;
}

static_assert(comment_table.size() == language_count(),
              "comment_table has one row for every Language");
static_assert(rows_in_order(), "comment_table lists the languages in their declared order");
} // namespace

std::optional<CommentTokens> comment_tokens(Language language) noexcept
{
    const CommentTokens &tokens =
        comment_table.at(static_cast<std::size_t>(std::to_underlying(language))).second;
    if (tokens.line.empty() && tokens.block_open.empty())
    {
        return std::nullopt;
    }
    return tokens;
}
} // namespace nenenib::core
