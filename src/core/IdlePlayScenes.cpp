// 起動画面の遊びの演出の入口（ADR 0203 の決定 4・6）。案の関数へ振り、起動画面に掛ける薄さと、
// 始まりの濃くなりと止めた後の薄れを掛ける。時計・乱数・libm に触れない（ARC-003 / ARC-007）。
#include "IdlePlayScenes.hpp"

#include "IdlePlay.hpp"
#include "IdlePlayKind.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

namespace nenenib::core
{
namespace
{
constexpr std::uint32_t opaque = 255;
constexpr std::uint32_t percent = 100;

// A と B が起動画面に掛ける薄さ（上限・仮の値 75%）。C は起動画面の字そのものを絵が描くので、薄さ
// （上限 100%）も C の絵が決める。
constexpr std::uint8_t veil_most =
    static_cast<std::uint8_t>((opaque * idle_play_veil_percent) / percent);

[[nodiscard]] IdlePlayScene veiled(IdlePlayScene scene)
{
    scene.veil = veil_most;
    return scene;
}

[[nodiscard]] IdlePlayScene drawn(const IdlePlayView &view, IdlePlayGrid grid,
                                  std::span<const IdlePlayLine> lines)
{
    switch (view.kind)
    {
    case IdlePlayKind::ink:
        return veiled(idle_ink_scene(view.seed, view.frame, grid, lines));
    case IdlePlayKind::pen:
        return veiled(idle_pen_scene(view.seed, view.frame, grid, lines));
    case IdlePlayKind::unravel:
        return idle_unravel_scene(view.seed, view.frame, grid, lines);
    }
    std::unreachable();
}

// 演出の濃さ（0〜255）。始まりの idle_play_fade_frames で 0 から濃くなり、止めた frame から
// idle_play_leave_frames で 0 へ薄れる。
[[nodiscard]] std::uint32_t strength_of(const IdlePlayView &view) noexcept
{
    const std::uint32_t rising =
        (std::min(view.frame, idle_play_fade_frames) * opaque) / idle_play_fade_frames;
    if (!view.left_frame.has_value())
    {
        return rising;
    }
    const std::uint32_t left = view.left_frame.value();
    const std::uint32_t since = view.frame > left ? view.frame - left : 0;
    const std::uint32_t rest = since >= idle_play_leave_frames ? 0 : idle_play_leave_frames - since;
    // 止めた時の濃さから薄れる（始まりの途中で止めても跳ねない）。
    const std::uint32_t at_leave =
        (std::min(left, idle_play_fade_frames) * opaque) / idle_play_fade_frames;
    return (at_leave * rest) / idle_play_leave_frames;
}

[[nodiscard]] std::uint8_t scaled(std::uint8_t opacity, std::uint32_t strength) noexcept
{
    return static_cast<std::uint8_t>((std::uint32_t{opacity} * strength) / opaque);
}

// 濃さを全部の不透明度に掛け、見えなくなった字と線を外す。
void faded(IdlePlayScene &scene, std::uint32_t strength)
{
    for (auto &glyph : scene.glyphs)
    {
        glyph.opacity = scaled(glyph.opacity, strength);
    }
    for (auto &stroke : scene.strokes)
    {
        stroke.opacity = scaled(stroke.opacity, strength);
    }
    std::erase_if(scene.glyphs, [](const IdleGlyph &glyph) { return glyph.opacity == 0; });
    std::erase_if(scene.strokes, [](const IdleStroke &stroke) { return stroke.opacity == 0; });
    if (scene.nib.has_value())
    {
        auto &nib = scene.nib.value();
        nib.opacity = scaled(nib.opacity, strength);
        if (nib.opacity == 0)
        {
            scene.nib.reset();
        }
    }
}
} // namespace

IdlePlayScene idle_play_scene(const IdlePlayView &view, IdlePlayGrid grid,
                              std::span<const IdlePlayLine> lines)
{
    auto scene = drawn(view, grid, lines);
    const std::uint32_t strength = strength_of(view);
    faded(scene, strength);
    scene.veil = static_cast<std::uint8_t>((std::uint32_t{scene.veil} * strength) / opaque);
    return scene;
}
} // namespace nenenib::core
