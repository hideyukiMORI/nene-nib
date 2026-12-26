#include "EmbeddedTypingSounds.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>

#include <windows.h>

namespace nenenib::adapters::win32
{
namespace
{
// 打鍵 4 つ・消し・改行の順。
using ResourceNames = std::array<const wchar_t *, 6>;

// TypingSounds.rc の名前（CNF-018 が照合する）。
[[nodiscard]] ResourceNames resource_names(core::TypingSoundKind kind) noexcept
{
    switch (kind)
    {
    case core::TypingSoundKind::portable:
        return {L"TYPEWRITER_PORTABLE_KEY_1", L"TYPEWRITER_PORTABLE_KEY_2",
                L"TYPEWRITER_PORTABLE_KEY_3", L"TYPEWRITER_PORTABLE_KEY_4",
                L"TYPEWRITER_PORTABLE_ERASE", L"TYPEWRITER_PORTABLE_BREAK"};
    case core::TypingSoundKind::office:
        return {L"TYPEWRITER_OFFICE_KEY_1", L"TYPEWRITER_OFFICE_KEY_2", L"TYPEWRITER_OFFICE_KEY_3",
                L"TYPEWRITER_OFFICE_KEY_4", L"TYPEWRITER_OFFICE_ERASE", L"TYPEWRITER_OFFICE_BREAK"};
    case core::TypingSoundKind::electric:
        return {L"TYPEWRITER_ELECTRIC_KEY_1", L"TYPEWRITER_ELECTRIC_KEY_2",
                L"TYPEWRITER_ELECTRIC_KEY_3", L"TYPEWRITER_ELECTRIC_KEY_4",
                L"TYPEWRITER_ELECTRIC_ERASE", L"TYPEWRITER_ELECTRIC_BREAK"};
    }
    std::unreachable();
}

// 見つからなければ空。
[[nodiscard]] std::span<const std::byte> embedded_bytes(const wchar_t *name) noexcept
{
    HRSRC__ *const found = FindResourceW(nullptr, name, RT_RCDATA);
    void *const loaded = found != nullptr ? LoadResource(nullptr, found) : nullptr;
    const void *const bytes = loaded != nullptr ? LockResource(loaded) : nullptr;
    if (bytes == nullptr)
    {
        return {};
    }
    return {static_cast<const std::byte *>(bytes), SizeofResource(nullptr, found)};
}
} // namespace

std::optional<TypingSoundWaves> embedded_typing_sounds(core::TypingSoundKind kind)
{
    std::array<std::span<const std::byte>, 6> waves{};
    std::ranges::transform(resource_names(kind), waves.begin(), embedded_bytes);
    if (std::ranges::any_of(waves, &std::span<const std::byte>::empty))
    {
        return std::nullopt;
    }
    const auto &[first, second, third, fourth, erase, line_break] = waves;
    return TypingSoundWaves{{first, second, third, fourth}, erase, line_break};
}
} // namespace nenenib::adapters::win32
