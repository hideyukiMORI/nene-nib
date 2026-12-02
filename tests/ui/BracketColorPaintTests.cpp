// 括弧の色分けの描く側（ADR 0193 の決定 5・6・11・#2093）。構文の色の区間に括弧の 1
// 字の区間を重ねる overlaid_runs（括弧の色が上・残りは構文の色・前から順に重ならない・run
// の数は構文の区間の数 + 2 × 括弧の数まで）と、虹の色の覚え
// BracketPaintMemo（オフで塗らない・同じテーマと色の数で作り直さない・ 1
// 色しか取れないテーマも塗る）を確かめる。画素は見ない（字形 run を切る道は構文の色と同じで
// SyntaxRenderTests が見る）。
#include "BracketPaintMemo.hpp"
#include "ColoredRun.hpp"
#include "ColoredRunOverlay.hpp"
#include "WindowChecks.hpp"

#include "BuiltinTheme.hpp"
#include "BuiltinThemes.hpp"
#include "EditorFeature.hpp"
#include "EditorSettings.hpp"
#include "FeatureCosts.hpp"
#include "IndentGuide.hpp"

#include <cstddef>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
namespace win32 = nenenib::ui::win32;
using Runs = std::vector<win32::ColoredRun>;

constexpr D2D1_COLOR_F red{1, 0, 0, 1};
constexpr D2D1_COLOR_F green{0, 1, 0, 1};
constexpr D2D1_COLOR_F blue{0, 0, 1, 1};
constexpr D2D1_COLOR_F gold{1, 1, 0, 1};

[[nodiscard]] bool same(const win32::ColoredRun &left, const win32::ColoredRun &right) noexcept
{
    return left.range.startPosition == right.range.startPosition &&
           left.range.length == right.range.length && left.color.r == right.color.r &&
           left.color.g == right.color.g && left.color.b == right.color.b &&
           left.color.a == right.color.a;
}

[[nodiscard]] bool same_runs(const Runs &left, const Runs &right) noexcept
{
    if (left.size() != right.size())
    {
        return false;
    }
    for (std::size_t index = 0; index < left.size(); ++index)
    {
        if (!same(left.at(index), right.at(index)))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] win32::ColoredRun run(UINT32 start, UINT32 length, const D2D1_COLOR_F &color)
{
    return win32::ColoredRun{DWRITE_TEXT_RANGE{start, length}, color};
}

void check_overlay()
{
    const Runs base{run(0, 10, red), run(12, 3, green)};
    const Runs over{run(2, 1, blue), run(5, 1, gold), run(11, 1, blue), run(13, 1, gold)};
    const auto overlaid = win32::overlaid_runs(base, over);
    expect(same_runs(overlaid, Runs{run(0, 2, red), run(2, 1, blue), run(3, 2, red),
                                    run(5, 1, gold), run(6, 4, red), run(11, 1, blue),
                                    run(12, 1, green), run(13, 1, gold), run(14, 1, green)}),
           "the brackets cut the syntax runs and sit above them in order");
    expect(overlaid.size() <= base.size() + (2 * over.size()),
           "the runs grow by at most two per bracket");
    expect(same_runs(win32::overlaid_runs(base, {}), base) &&
               same_runs(win32::overlaid_runs({}, over), over),
           "no brackets keep the syntax runs and no syntax runs keep the brackets");
    expect(same_runs(win32::overlaid_runs(Runs{run(4, 1, red)}, Runs{run(4, 1, blue)}),
                     Runs{run(4, 1, blue)}) &&
               same_runs(win32::overlaid_runs(Runs{run(0, 3, red)}, Runs{run(0, 1, blue)}),
                         Runs{run(0, 1, blue), run(1, 2, red)}),
           "a bracket covering a whole run or its start replaces that part");
}

void check_paint_memo()
{
    const auto &aubergine = nenenib::core::theme_of(nenenib::core::BuiltinTheme::ubuntu_aubergine);
    const auto &quiet = nenenib::core::theme_of(nenenib::core::BuiltinTheme::quiet);
    auto settings = nenenib::core::default_editor_settings();
    win32::BracketPaintMemo memo;
    memo.begin(settings, aubergine.body, aubergine.ui);
    expect(memo.shown() == nullptr && memo.made() == 0,
           "with the feature off the frame paints no bracket and makes no rainbow");
    settings =
        nenenib::core::feature_set(settings, nenenib::core::EditorFeature::bracket_colors, true);
    memo.begin(settings, aubergine.body, aubergine.ui);
    memo.begin(settings, aubergine.body, aubergine.ui);
    const auto expected = nenenib::core::rainbow_colors(aubergine.body, aubergine.ui,
                                                        settings.indent_guide_color_count);
    expect(memo.shown() != nullptr && memo.made() == 1 && memo.shown()->count == expected.count &&
               memo.shown()->colors.at(0) == expected.colors.at(0),
           "the same theme and color count reuse the rainbow of the indent guides");
    memo.begin(settings, quiet.body, quiet.ui);
    expect(memo.made() == 2 && memo.shown() != nullptr && memo.shown()->count == 1,
           "a theme with one color still paints the brackets in it");
    settings.indent_guide_color_count = 6;
    memo.begin(settings, aubergine.body, aubergine.ui);
    expect(memo.made() == 3, "the color count makes it again");
    const auto off =
        nenenib::core::feature_set(settings, nenenib::core::EditorFeature::bracket_colors, false);
    memo.begin(off, aubergine.body, aubergine.ui);
    expect(memo.shown() == nullptr, "turning the feature off paints nothing");
}
} // namespace

void verify_bracket_color_paint()
{
    check_overlay();
    check_paint_memo();
}
} // namespace nenenib::tests::ui
