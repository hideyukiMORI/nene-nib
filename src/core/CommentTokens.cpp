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

// 記号の表（ADR 0165 の追補 A1）。i 行目が i 番目の Language の記号。行の無い言語を足すと下の
// static_assert が落ちる。
constexpr std::array<CommentTokens, 42> comment_table{{
    no_comment,                   // plain
    markup,                       // markdown
    markup,                       // html
    slashes,                      // c
    slashes,                      // cpp
    hash,                         // python
    no_comment,                   // json
    slashes,                      // javascript
    slashes,                      // typescript
    hash,                         // yaml
    hash,                         // toml
    markup,                       // xml
    stars,                        // css
    hash,                         // powershell
    hash,                         // shell
    hash,                         // cmake
    hash,                         // gdscript
    semicolon,                    // dosini
    semicolon,                    // gdresource
    slashes,                      // cs
    slashes,                      // rust
    slashes,                      // go
    slashes,                      // php
    dashes,                       // sql
    dashes,                       // lua
    hash,                         // dockerfile
    slashes,                      // java
    slashes,                      // kotlin
    slashes,                      // dart
    slashes,                      // zig
    hash,                         // terraform
    hash,                         // make
    CommentTokens{"REM", "", ""}, // batch
    hash,                         // ruby
    slashes,                      // swift
    slashes,                      // scala
    dashes,                       // haskell
    hash,                         // elixir
    hash,                         // r
    hash,                         // perl
    markup,                       // vue
    markup,                       // svelte
}};

static_assert(comment_table.size() == language_count(),
              "comment_table has one row for every Language");
} // namespace

std::optional<CommentTokens> comment_tokens(Language language) noexcept
{
    const CommentTokens &tokens =
        comment_table.at(static_cast<std::size_t>(std::to_underlying(language)));
    if (tokens.line.empty() && tokens.block_open.empty())
    {
        return std::nullopt;
    }
    return tokens;
}
} // namespace nenenib::core
