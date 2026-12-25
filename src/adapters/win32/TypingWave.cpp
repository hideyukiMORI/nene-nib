#include "TypingWave.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using Bytes = std::span<const std::byte>;

constexpr std::size_t name_size = 4;
constexpr std::size_t chunk_header_size = 8;
constexpr std::size_t riff_header_size = 12;
constexpr std::size_t format_size = 16;
constexpr std::uint16_t pcm_format = 1;

// 呼び出し側が範囲を確かめた後だけ読む。
template <typename Number> [[nodiscard]] Number little_endian(Bytes bytes, std::size_t at) noexcept
{
    std::uint32_t value = 0;
    std::uint32_t shift = 0;
    for (const std::byte byte : bytes.subspan(at, sizeof(Number)))
    {
        value |= std::to_integer<std::uint32_t>(byte) << shift;
        shift += 8U;
    }
    return static_cast<Number>(value);
}

[[nodiscard]] bool named(Bytes bytes, std::size_t at, std::string_view name) noexcept
{
    return std::ranges::equal(bytes.subspan(at, name_size), name, {}, {},
                              [](char letter) { return static_cast<std::byte>(letter); });
}

[[nodiscard]] bool wanted_format(Bytes format) noexcept
{
    constexpr std::uint16_t block = typing_wave_channels * typing_wave_bits / 8U;
    return format.size() >= format_size && little_endian<std::uint16_t>(format, 0) == pcm_format &&
           little_endian<std::uint16_t>(format, 2) == typing_wave_channels &&
           little_endian<std::uint32_t>(format, 4) == typing_wave_rate &&
           little_endian<std::uint32_t>(format, 8) == typing_wave_rate * block &&
           little_endian<std::uint16_t>(format, 12) == block &&
           little_endian<std::uint16_t>(format, 14) == typing_wave_bits;
}

// RIFF の中身（"WAVE" の後ろ）。書いてある大きさがバイト列より大きければ値なし。
[[nodiscard]] std::optional<Bytes> riff_body(Bytes file) noexcept
{
    if (file.size() < riff_header_size || !named(file, 0, "RIFF") || !named(file, 8, "WAVE"))
    {
        return std::nullopt;
    }
    const std::size_t size = little_endian<std::uint32_t>(file, name_size);
    if (size < name_size || size > file.size() - chunk_header_size)
    {
        return std::nullopt;
    }
    return file.subspan(riff_header_size, size - name_size);
}

// 先頭の塊の中身と、その後ろ（奇数の塊の後ろには 1 byte の詰め物がある）。
[[nodiscard]] std::optional<std::pair<Bytes, Bytes>> first_chunk(Bytes body) noexcept
{
    if (body.size() < chunk_header_size)
    {
        return std::nullopt;
    }
    const std::size_t size = little_endian<std::uint32_t>(body, name_size);
    const Bytes rest = body.subspan(chunk_header_size);
    if (size > rest.size())
    {
        return std::nullopt;
    }
    return std::pair{rest.first(size), rest.subspan(std::min(size + size % 2U, rest.size()))};
}
// 名前 name の最初の塊の中身と、その後ろ。壊れた塊に当たるか、見つからなければ値なし。
[[nodiscard]] std::optional<std::pair<Bytes, Bytes>> chunk_named(Bytes body,
                                                                 std::string_view name) noexcept
{
    auto chunk = first_chunk(body);
    while (chunk.has_value() && !named(body, 0, name))
    {
        body = chunk.value().second;
        chunk = first_chunk(body);
    }
    return chunk;
}
} // namespace

// 形式の塊の後ろから音の塊を探すので、形式の無い音も拒む。
std::optional<std::span<const std::byte>> typing_wave_pcm(std::span<const std::byte> file) noexcept
{
    const auto body = riff_body(file);
    const auto format = body.has_value() ? chunk_named(body.value(), "fmt ") : std::nullopt;
    if (!format.has_value() || !wanted_format(format.value().first))
    {
        return std::nullopt;
    }
    const auto data = chunk_named(format.value().second, "data");
    if (!data.has_value() || data.value().first.empty() ||
        data.value().first.size() % sizeof(std::int16_t) != 0)
    {
        return std::nullopt;
    }
    return data.value().first;
}
} // namespace nenenib::adapters::win32
