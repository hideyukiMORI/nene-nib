#include "ClosingTagVimKeys.hpp"

#include "ClosingTagClose.hpp"
#include "ClosingTagName.hpp"
#include "Offset.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimCharacterBoundary.hpp"
#include "VimSpecialKey.hpp"

#include <string_view>
#include <variant>

namespace nenenib::core
{
namespace
{
// `<C-g>` は fixture の記法と同じ U+0007 の字（VimKeyNames.hpp の表）。
constexpr char32_t control_g = U'\x07';

void append_undo_break(std::vector<VimKey> &keys)
{
    keys.emplace_back(VimCharacter{control_g});
    keys.emplace_back(VimCharacter{U'u'});
}

void append_text(std::vector<VimKey> &keys, std::string_view text)
{
    Offset at{0};
    while (at.value < text.size())
    {
        keys.emplace_back(VimCharacter{code_point_at(text, at)});
        at = next_code_point(text, at);
    }
}

// text の Vim の 1 文字ごとに `<C-g>U<Left>`（`<Left>` は Vim の 1
// 文字を戻る・結合文字を割らない）。
void append_lefts(std::vector<VimKey> &keys, std::string_view text)
{
    Offset at{0};
    while (at.value < text.size())
    {
        keys.emplace_back(VimCharacter{control_g});
        keys.emplace_back(VimCharacter{U'U'});
        keys.emplace_back(VimSpecialKey::arrow_left);
        at = vim_character_end(text, at);
    }
}
} // namespace

std::vector<VimKey> closing_tag_vim_keys(const ClosingTagInsert &insert)
{
    std::vector<VimKey> keys;
    append_undo_break(keys);
    std::visit([&keys](const auto &tag) { append_text(keys, tag.text); }, insert);
    // `>` の閉じタグはキャレットを入れた字の頭へ、`</` の名前は終わりのまま（ClosingTagName）。
    if (std::holds_alternative<ClosingTagClose>(insert))
    {
        append_lefts(keys, std::get<ClosingTagClose>(insert).text);
    }
    append_undo_break(keys);
    return keys;
}
} // namespace nenenib::core
