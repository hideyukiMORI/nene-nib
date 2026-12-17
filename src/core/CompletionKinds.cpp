#include "CompletionKinds.hpp"

#include <array>
#include <cstddef>
#include <utility>

namespace nenenib::core
{
namespace
{
using enum CompletionKind;

// LSP 3.17 の `CompletionItemKind` の番号の順（0 は使わない）。
constexpr std::array<CompletionKind, 26> lsp_kinds{
    word,     // 0（仕様に無い）
    word,     // 1 Text
    function, // 2 Method
    function, // 3 Function
    function, // 4 Constructor
    variable, // 5 Field
    variable, // 6 Variable
    type,     // 7 Class
    type,     // 8 Interface
    module,   // 9 Module
    variable, // 10 Property
    constant, // 11 Unit
    constant, // 12 Value
    type,     // 13 Enum
    keyword,  // 14 Keyword
    snippet,  // 15 Snippet
    constant, // 16 Color
    module,   // 17 File
    variable, // 18 Reference
    module,   // 19 Folder
    constant, // 20 EnumMember
    constant, // 21 Constant
    type,     // 22 Struct
    variable, // 23 Event
    keyword,  // 24 Operator
    type,     // 25 TypeParameter
};
} // namespace

CompletionKind completion_kind_of_lsp(std::optional<std::uint64_t> kind)
{
    const std::uint64_t number = kind.value_or(0);
    return number < lsp_kinds.size() ? lsp_kinds.at(static_cast<std::size_t>(number)) : word;
}

std::string_view completion_kind_word(CompletionKind kind) noexcept
{
    switch (kind)
    {
    case function:
        return "fn";
    case type:
        return "type";
    case variable:
        return "var";
    case constant:
        return "const";
    case module:
        return "mod";
    case keyword:
        return "key";
    case word:
        return "word";
    case snippet:
        return "snip";
    }
    std::unreachable();
}

RgbColor completion_kind_color(const SyntaxPalette &palette, CompletionKind kind) noexcept
{
    switch (kind)
    {
    case function:
        return palette.function;
    case type:
        return palette.type;
    case variable:
        return palette.foreground;
    case constant:
        return palette.constant;
    case module:
        return palette.operators;
    case keyword:
        return palette.keyword;
    case word:
        return palette.comment;
    case snippet:
        return palette.string;
    }
    std::unreachable();
}
} // namespace nenenib::core
