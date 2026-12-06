// window.v1 の形の読み書き（ADR 0199 の決定 2・codec は adapters・ADR 0020）。
#include "WindowPlacementCodec.hpp"

#include "KeyValueFields.hpp"
#include "WindowFit.hpp"

#include <array>
#include <charconv>
#include <cstdint>
#include <format>
#include <optional>
#include <string_view>
#include <system_error>

namespace nenenib::adapters::win32
{
namespace
{
using Failure = application::WindowPlacementFailure;

constexpr std::array<std::string_view, 3> head_keys{"version", "restore", "placed"};
constexpr std::array<std::string_view, 6> placement_keys{"x",      "y",   "width",
                                                         "height", "dpi", "maximized"};

[[nodiscard]] std::optional<bool> flag(std::string_view text, std::string_view yes,
                                       std::string_view no) noexcept
{
    if (text == yes)
    {
        return true;
    }
    if (text == no)
    {
        return false;
    }
    return std::nullopt;
}

// 符号つきの十進（先頭の `+` と数の間の空白は受けない。値の周りの空白は KeyValueFields が先に
// 削るので、`x = 10` は受ける）。
template <typename Integer> [[nodiscard]] std::optional<Integer> number(std::string_view text)
{
    Integer value{};
    const auto *const end = text.data() + text.size();
    const auto [stop, error] = std::from_chars(text.data(), end, value);
    if (text.empty() || error != std::errc{} || stop != end)
    {
        return std::nullopt;
    }
    return value;
}

// 鍵の集合が閉じているか（placed なら 9 鍵、そうでなければ 3 鍵）。
[[nodiscard]] bool keys_closed(const KeyValueFields &fields, bool placed)
{
    const std::size_t expected = head_keys.size() + (placed ? placement_keys.size() : 0U);
    if (fields.size() != expected)
    {
        return false;
    }
    const auto has = [&fields](std::string_view key) { return fields.contains(key); };
    for (const std::string_view key : head_keys)
    {
        if (!has(key))
        {
            return false;
        }
    }
    if (!placed)
    {
        return true;
    }
    for (const std::string_view key : placement_keys)
    {
        if (!has(key))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::optional<core::WindowPlacement> placement_of(const KeyValueFields &fields)
{
    const auto x = number<std::int32_t>(fields.find("x")->second);
    const auto y = number<std::int32_t>(fields.find("y")->second);
    const auto width = number<std::int32_t>(fields.find("width")->second);
    const auto height = number<std::int32_t>(fields.find("height")->second);
    const auto dpi = number<std::uint32_t>(fields.find("dpi")->second);
    const auto maximized = flag(fields.find("maximized")->second, "yes", "no");
    if (!x || !y || !width || !height || !dpi || !maximized)
    {
        return std::nullopt;
    }
    const core::WindowPlacement placement{x.value(),      y.value(),   width.value(),
                                          height.value(), dpi.value(), maximized.value()};
    if (!core::window_placement_valid(placement))
    {
        return std::nullopt;
    }
    return placement;
}
} // namespace

std::expected<application::WindowMemory, Failure> decode_window_memory(std::string_view bytes)
{
    if (bytes.size() > maximum_window_placement_bytes)
    {
        return std::unexpected(Failure::too_large);
    }
    const auto fields = key_value_fields(bytes);
    if (!fields)
    {
        return std::unexpected(Failure::malformed);
    }
    const auto &read = fields.value();
    const auto version = read.find("version");
    if (version == read.end())
    {
        return std::unexpected(Failure::malformed);
    }
    if (version->second != "1")
    {
        return std::unexpected(Failure::unsupported_version);
    }
    const auto restore = read.find("restore");
    const auto placed = read.find("placed");
    if (restore == read.end() || placed == read.end())
    {
        return std::unexpected(Failure::malformed);
    }
    const auto restoring = flag(restore->second, "on", "off");
    const auto recorded = flag(placed->second, "yes", "no");
    if (!restoring || !recorded || !keys_closed(read, recorded.value()))
    {
        return std::unexpected(Failure::malformed);
    }
    if (!recorded.value())
    {
        return application::WindowMemory{restoring.value(), std::nullopt};
    }
    const auto placement = placement_of(read);
    if (!placement)
    {
        return std::unexpected(Failure::malformed);
    }
    return application::WindowMemory{restoring.value(), placement};
}

std::string encode_window_memory(const application::WindowMemory &memory)
{
    std::string text =
        std::format("version=1\nrestore={}\nplaced={}\n", memory.restore ? "on" : "off",
                    memory.placement.has_value() ? "yes" : "no");
    if (memory.placement.has_value())
    {
        const auto &placement = memory.placement.value();
        text += std::format("x={}\ny={}\nwidth={}\nheight={}\ndpi={}\nmaximized={}\n", placement.x,
                            placement.y, placement.width, placement.height, placement.dpi,
                            placement.maximized ? "yes" : "no");
    }
    return text;
}
} // namespace nenenib::adapters::win32
