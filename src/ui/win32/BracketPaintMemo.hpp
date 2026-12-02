#pragma once

#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "IndentGuide.hpp"
#include "Palette.hpp"
#include "RainbowColors.hpp"
#include "SyntaxPalette.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>

namespace nenenib::ui::win32
{
// 括弧の色分けの虹の色の覚え（ADR 0193 の決定 5・6・11・#2093）。renderer が 1 つ持ち、frame の
// 初めに begin を呼ぶ。`features=bracketcolors` がオフなら真偽を 1 つ読んで塗らない印だけを立てる。
// オンなら、色の数（インデントガイドと同じ indent_guide_color_count・施主の「同じ並び」）と
// rainbow_colors が読む本文の色（foreground と rainbow_roles）が前と同じなら前の値を使い、どれかが
// 変われば core の rainbow_colors で作り直す（テーマ・設定を変えた frame）。renderer を作り直すと
// 空から始まる。
class BracketPaintMemo final
{
  public:
    void begin(const core::EditorSettings &settings, const core::SyntaxPalette &syntax,
               const core::Palette &palette)
    {
        shown_ = core::feature_enabled(settings, core::EditorFeature::bracket_colors);
        if (!shown_ || same_source(settings, syntax))
        {
            return;
        }
        rainbow_ = core::rainbow_colors(syntax, palette, settings.indent_guide_color_count);
        syntax_ = syntax;
        wanted_ = settings.indent_guide_color_count;
        ++made_;
    }

    // その frame の虹の色。オフの frame と、1 色も取れなかったテーマでは空（構文の色のまま）。
    [[nodiscard]] const core::RainbowColors *shown() const noexcept
    {
        return shown_ && rainbow_.has_value() && rainbow_.value().count > 0 ? &rainbow_.value()
                                                                            : nullptr;
    }

    // 作り直した回数（試験が覚えの効きを数える）。
    [[nodiscard]] std::size_t made() const noexcept
    {
        return made_;
    }

  private:
    [[nodiscard]] bool same_source(const core::EditorSettings &settings,
                                   const core::SyntaxPalette &syntax) const noexcept
    {
        return rainbow_.has_value() && wanted_ == settings.indent_guide_color_count &&
               syntax_.foreground == syntax.foreground &&
               std::ranges::all_of(core::rainbow_roles, [this, &syntax](const auto role)
                                   { return syntax_.*role == syntax.*role; });
    }

    std::optional<core::RainbowColors> rainbow_{};
    core::SyntaxPalette syntax_{};
    std::size_t wanted_ = 0;
    std::size_t made_ = 0;
    bool shown_ = false;
};
} // namespace nenenib::ui::win32
