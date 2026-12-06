#include "EmmetEscape.hpp"

#include <cstddef>

namespace nenenib::core
{
std::string emmet_unescaped(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    std::size_t at = 0;
    while (at < text.size())
    {
        const std::size_t letter = text[at] == '\\' ? at + 1 : at;
        if (letter < text.size())
        {
            out += text[letter];
        }
        at = letter + 1;
    }
    return out;
}
} // namespace nenenib::core
