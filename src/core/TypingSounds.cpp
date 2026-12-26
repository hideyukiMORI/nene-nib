// タイプライターの音の純関数（ADR 0211）。`features=` の名前の読み書きは FeatureCosts の
// feature_enabled と feature_set を通す。
#include "TypingSounds.hpp"

#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "IntegerHash.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundKind.hpp"
#include "VimCharacter.hpp"
#include "VimKey.hpp"
#include "VimSpecialKey.hpp"

#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

namespace nenenib::core
{
namespace
{
[[nodiscard]] std::optional<TypingSoundCue> special_cue(VimSpecialKey key) noexcept
{
    switch (key)
    {
    case VimSpecialKey::enter:
        return TypingSoundCue::line_break;
    case VimSpecialKey::backspace:
    case VimSpecialKey::delete_key:
    case VimSpecialKey::control_w:
    case VimSpecialKey::control_u:
        return TypingSoundCue::erase;
    case VimSpecialKey::escape:
    case VimSpecialKey::arrow_left:
    case VimSpecialKey::arrow_right:
    case VimSpecialKey::arrow_up:
    case VimSpecialKey::arrow_down:
    case VimSpecialKey::control_r:
    case VimSpecialKey::home:
    case VimSpecialKey::end:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_b:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_a:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_e:
    case VimSpecialKey::control_y:
    case VimSpecialKey::control_n:
    case VimSpecialKey::control_p:
    case VimSpecialKey::control_t:
        return std::nullopt;
    }
    std::unreachable();
}
} // namespace

TypingSoundKind typewriter_kind_of(const EditorSettings &settings) noexcept
{
    for (const auto &[kind, feature] : typing_sound_kinds)
    {
        if (feature.has_value() && feature_enabled(settings, feature.value()))
        {
            return kind;
        }
    }
    return typing_sound_kinds.front().first;
}

std::optional<TypingSoundKind> typewriter_sound_of(const EditorSettings &settings) noexcept
{
    if (!feature_enabled(settings, EditorFeature::typewriter))
    {
        return std::nullopt;
    }
    return typewriter_kind_of(settings);
}

EditorSettings typewriter_switched(EditorSettings settings, bool on)
{
    return feature_set(std::move(settings), EditorFeature::typewriter, on);
}

EditorSettings typewriter_kind_chosen(EditorSettings settings, TypingSoundKind kind)
{
    for (const auto &[listed, feature] : typing_sound_kinds)
    {
        if (feature.has_value())
        {
            settings = feature_set(std::move(settings), feature.value(), listed == kind);
        }
    }
    return settings;
}

std::uint8_t typing_sound_variants(TypingSoundCue cue) noexcept
{
    constexpr std::uint8_t key_sounds = 4;
    switch (cue)
    {
    case TypingSoundCue::key:
        return key_sounds;
    case TypingSoundCue::erase:
    case TypingSoundCue::line_break:
        return 1;
    }
    std::unreachable();
}

std::uint8_t typing_sound_variant(TypingSoundCue cue, std::uint32_t serial,
                                  std::optional<std::uint8_t> last) noexcept
{
    const std::uint32_t count = typing_sound_variants(cue);
    const std::uint32_t picked = mixed32(serial) % count;
    const bool again = last.has_value() && last.value() == picked;
    return static_cast<std::uint8_t>(again ? (picked + 1U) % count : picked);
}

bool held_typing_sound_due(TypingSoundCue cue, std::uint32_t pressed_at,
                           std::optional<std::uint32_t> sounded_at) noexcept
{
    switch (cue)
    {
    case TypingSoundCue::key:
    case TypingSoundCue::erase:
        return !sounded_at.has_value() || pressed_at - sounded_at.value() >= held_typing_sound_gap;
    case TypingSoundCue::line_break:
        return false;
    }
    std::unreachable();
}

std::optional<TypingSoundCue> vim_typing_cue(const VimKey &key) noexcept
{
    if (const auto *special = std::get_if<VimSpecialKey>(&key); special != nullptr)
    {
        return special_cue(*special);
    }
    // 残りは確定した検索の鍵（VimSearchPattern）で、INSERT には来ない。
    const auto *character = std::get_if<VimCharacter>(&key);
    if (character == nullptr)
    {
        return std::nullopt;
    }
    return character->code == U'\n' ? TypingSoundCue::line_break : TypingSoundCue::key;
}
} // namespace nenenib::core
