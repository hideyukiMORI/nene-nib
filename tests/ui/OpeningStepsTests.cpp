// Issue #2373: 窓を作り終える道の、最初の frame の後の列（ADR 0206 の決定 3）。`.nibrc`
// を読む合図は 先頭で 1 回、モーダルの箱（中で打った鍵を回す段）より前。最初の frame が frame
// の待ちで飛ばされた 起動でも start_rendering は成功を返して同じ列を流すので、読みは鍵より先に来る
// （FirstFramePresented に結ばない・#2368 の §7 の 2）。
#include "OpeningStep.hpp"
#include "OpeningSteps.hpp"
#include "WindowChecks.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

namespace nenenib::tests::ui
{
namespace
{
using nenenib::ui::win32::opening_step_pumps_messages;
using nenenib::ui::win32::opening_steps;
using nenenib::ui::win32::OpeningStep;
using nenenib::ui::win32::run_opening_steps;

void verify_nibrc_before_keys()
{
    std::vector<OpeningStep> ran;
    run_opening_steps([&ran](OpeningStep step) { ran.push_back(step); });
    expect(std::ranges::equal(ran, opening_steps), "the runner walks the opening steps in order");
    expect(std::ranges::count(ran, OpeningStep::read_nibrc) == 1 &&
               ran.front() == OpeningStep::read_nibrc,
           "the window sends ReadNibrc once, first after the first frame (drawn or skipped)");
    const auto read = std::ranges::find(ran, OpeningStep::read_nibrc);
    const auto pumping = std::ranges::find_if(ran, opening_step_pumps_messages);
    expect(pumping != ran.end() &&
               std::distance(ran.begin(), read) < std::distance(ran.begin(), pumping),
           "no modal box can take a typed key before .nibrc is read");
    expect(!opening_step_pumps_messages(OpeningStep::read_nibrc),
           "reading .nibrc itself pumps no window messages");
}
} // namespace

void verify_opening_steps()
{
    verify_nibrc_before_keys();
}
} // namespace nenenib::tests::ui
