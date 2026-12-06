#include "CompletionGhost.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::application
{
namespace
{
constexpr unsigned char first_printable = 0x20;
constexpr unsigned char delete_byte = 0x7F;
} // namespace

std::optional<std::string> ghost_remainder(std::string_view typed, std::string_view inserted)
{
    if (!inserted.starts_with(typed))
    {
        return std::nullopt;
    }
    const std::string_view rest = inserted.substr(typed.size());
    // 制御文字（CR・LF・Tab を含む U+0000〜U+001F と U+007F・UTF-8 では必ず 1 バイト）の手前まで。
    // 本文の表示と桁がずれる字を描かない（#2184 のレビュー 4）。探しは find_if（find_first_of は
    // MSVC STL で memchr を引き、ARC-003 の許可の外）。
    const auto end = std::ranges::find_if(rest,
                                          [](char value)
                                          {
                                              const auto byte = static_cast<unsigned char>(value);
                                              return byte < first_printable || byte == delete_byte;
                                          });
    const std::string_view line(rest.begin(), end);
    if (line.empty())
    {
        return std::nullopt;
    }
    return std::string(line);
}
} // namespace nenenib::application
