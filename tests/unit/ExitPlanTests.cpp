// scope `--exit-plan` の単体テスト（ADR 0133 の決定 2・5）。窓の終わり方ごとの未保存の扱いの表
// exit_plan の全組み合わせと、描画を失って閉じたときの一覧と履歴（窓を閉じたときと同じ）と、
// 描けなかった frame の次の一歩 render_step（ADR 0133 の 2026-12-15 の追補・#2287）。
#include "DocumentView.hpp"
#include "Editing.hpp"
#include "EditorController.hpp"
#include "EndSession.hpp"
#include "ExitCause.hpp"
#include "ExitPlan.hpp"
#include "FilePath.hpp"
#include "InsertText.hpp"
#include "OpenDocument.hpp"
#include "RenderFault.hpp"
#include "RenderNext.hpp"
#include "RenderStep.hpp"
#include "SaveState.hpp"
#include "Scopes.hpp"
#include "ScriptedFiles.hpp"
#include "ScriptedHistory.hpp"
#include "ScriptedSession.hpp"
#include "SessionEnd.hpp"
#include "TabTitle.hpp"
#include "TestSupport.hpp"
#include "TextEncoding.hpp"
#include "UnsavedTab.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace nenenib::tests
{
namespace
{
using nenenib::application::DocumentView;
using nenenib::application::EndSession;
using nenenib::application::exit_plan;
using nenenib::application::ExitCause;
using nenenib::application::ExitPlan;
using nenenib::application::InsertText;
using nenenib::application::OpenDocument;
using nenenib::application::render_step;
using nenenib::application::RenderFault;
using nenenib::application::RenderStep;
using nenenib::application::SessionEnd;
using nenenib::core::FilePath;
using nenenib::core::SaveState;

// 経路 × 未保存の数 → 扱い。未保存が無ければどの経路もすぐ終わる。1 本と 3 本で数ではなく有無が
// 決めることを見る。
using PlanRow = std::tuple<ExitCause, std::size_t, ExitPlan>;
constexpr std::array<PlanRow, 9> plan_rows{{
    {ExitCause::user_close, 0, ExitPlan::leave_now},
    {ExitCause::user_close, 1, ExitPlan::confirm_each_tab},
    {ExitCause::user_close, 3, ExitPlan::confirm_each_tab},
    {ExitCause::rendering_lost, 0, ExitPlan::leave_now},
    {ExitCause::rendering_lost, 1, ExitPlan::confirm_each_tab_without_cancel},
    {ExitCause::rendering_lost, 3, ExitPlan::confirm_each_tab_without_cancel},
    {ExitCause::session_end, 0, ExitPlan::leave_now},
    {ExitCause::session_end, 1, ExitPlan::block_session_end},
    {ExitCause::session_end, 3, ExitPlan::block_session_end},
}};

void verify_plan_rows()
{
    for (const auto &[cause, unsaved, plan] : plan_rows)
    {
        const std::string description = "the exit plan follows the table for cause " +
                                        std::to_string(static_cast<int>(cause)) + " with " +
                                        std::to_string(unsaved) + " unsaved tabs";
        expect(exit_plan(cause, unsaved) == plan, description.c_str());
    }
}

// 失敗の分け方 × frame の待ちが続けて立たなかった回数 → 次の一歩と次の数。device lost は数に依らず
// 作り直し、ほかの描画の失敗は数に依らず終わりで、どちらも数を変えない。frame の待ちは数を 1 増やし
// （最大値で止める）、3 回まで飛ばし、4 回目で作り直し、作り直した後の 5 回目で終わり（上限は
// frame_wait_skip_limit の 1 か所）。
constexpr std::uint32_t most = std::numeric_limits<std::uint32_t>::max();
using StepRow = std::tuple<RenderFault, std::uint32_t, RenderStep, std::uint32_t>;
constexpr std::array<StepRow, 15> step_rows{{
    {RenderFault::device_lost, 0, RenderStep::recover, 0},
    {RenderFault::device_lost, 3, RenderStep::recover, 3},
    {RenderFault::device_lost, 4, RenderStep::recover, 4},
    {RenderFault::device_lost, most, RenderStep::recover, most},
    {RenderFault::other, 0, RenderStep::abandon, 0},
    {RenderFault::other, 2, RenderStep::abandon, 2},
    {RenderFault::other, 3, RenderStep::abandon, 3},
    {RenderFault::other, 4, RenderStep::abandon, 4},
    {RenderFault::other, most, RenderStep::abandon, most},
    {RenderFault::frame_wait, 0, RenderStep::skip_frame, 1},
    {RenderFault::frame_wait, 1, RenderStep::skip_frame, 2},
    {RenderFault::frame_wait, 2, RenderStep::skip_frame, 3},
    {RenderFault::frame_wait, 3, RenderStep::recover, 4},
    {RenderFault::frame_wait, 4, RenderStep::abandon, 5},
    {RenderFault::frame_wait, most, RenderStep::abandon, most},
}};

void verify_render_steps()
{
    static_assert(application::frame_wait_skip_limit == 3,
                  "the table above is written for three skipped frames");
    for (const auto &[fault, skipped, step, next] : step_rows)
    {
        const std::string description = "the render step follows the table for fault " +
                                        std::to_string(static_cast<int>(fault)) + " after " +
                                        std::to_string(skipped) + " missed frames";
        const auto decided = render_step(fault, skipped);
        expect(decided.step == step && decided.skipped_frames == next, description.c_str());
    }
}

// 窓は返った数を置くだけ。待ちが立たない frame を続けて流すと、3 回飛ばして作り直し、作り直した
// 後の frame で終わる。device lost の作り直しは数を変えない。
void verify_render_step_fold()
{
    std::uint32_t skipped = 0;
    std::vector<RenderStep> steps;
    for (int frame = 0; frame < 5; ++frame)
    {
        const auto decided = render_step(RenderFault::frame_wait, skipped);
        steps.push_back(decided.step);
        skipped = decided.skipped_frames;
    }
    expect(steps == std::vector<RenderStep>{RenderStep::skip_frame, RenderStep::skip_frame,
                                            RenderStep::skip_frame, RenderStep::recover,
                                            RenderStep::abandon},
           "missed frame waits skip three frames, rebuild once and then give up");
    const auto lost = render_step(RenderFault::device_lost, 2);
    const auto after_lost = render_step(RenderFault::frame_wait, lost.skipped_frames);
    expect(lost.step == RenderStep::recover && after_lost.step == RenderStep::skip_frame,
           "a device lost rebuild keeps the count of missed frame waits");
}

[[nodiscard]] DocumentView tab_in(SaveState state)
{
    return DocumentView{
        nenenib::core::tab_title_for(std::nullopt, state, nenenib::core::DisplayLanguage::japanese),
        std::nullopt, nenenib::core::TextEncoding::utf8, state, std::nullopt};
}

void verify_unsaved_count()
{
    expect(application::unsaved_tab_count({}) == 0, "no tabs have no unsaved tab");
    const std::vector<DocumentView> tabs{tab_in(SaveState::saved), tab_in(SaveState::modified),
                                         tab_in(SaveState::saved), tab_in(SaveState::modified)};
    expect(application::unsaved_tab_count(tabs) == 2, "every unsaved tab is counted once");
}

[[nodiscard]] OpenDocument open_at(std::string_view text)
{
    auto parsed = FilePath::parse(text);
    expect(parsed.has_value(), "the exit plan contract path parses");
    return OpenDocument{std::move(parsed).value()};
}

// a.txt と b.txt を開いて b に 1 文字足した窓を、reason で閉じる。
void end_two_tabs(Editing &editing, SessionEnd reason)
{
    editing.files().hold_at("C:\\work\\a.txt", Bytes{"a\n"});
    editing.files().hold_at("C:\\work\\b.txt", Bytes{"b\n"});
    applied(editing.controller(), open_at("C:\\work\\a.txt"));
    applied(editing.controller(), open_at("C:\\work\\b.txt"));
    applied(editing.controller(), InsertText{"x"});
    applied(editing.controller(), EndSession{reason});
}

[[nodiscard]] std::vector<std::string> session_names(Editing &editing)
{
    std::vector<std::string> names;
    const auto &written = editing.session().written();
    if (written.has_value())
    {
        for (const auto &tab : written.value().tabs)
        {
            names.emplace_back(tab.path.file_name());
        }
        names.push_back(">" + std::to_string(written.value().active));
    }
    return names;
}

[[nodiscard]] std::vector<std::string> history_names(Editing &editing)
{
    std::vector<std::string> names;
    const auto &written = editing.history().written();
    if (written.has_value())
    {
        for (const auto &path : written.value().files)
        {
            names.emplace_back(path.file_name());
        }
    }
    return names;
}

// 描画を失って閉じた窓は、窓を閉じたときと同じ一覧と履歴を 1 回ずつ書く（ADR 0133 の決定 1）。
void verify_rendering_lost_session()
{
    Editing closed;
    end_two_tabs(closed, SessionEnd::window_closed);
    Editing lost;
    end_two_tabs(lost, SessionEnd::rendering_lost);
    expect(session_names(lost) == std::vector<std::string>{"a.txt", "b.txt", ">1"} &&
               session_names(lost) == session_names(closed),
           "a window that lost rendering remembers the same tabs as a closed window");
    expect(lost.session().writes() == 1 && closed.session().writes() == 1,
           "a window that lost rendering writes the list once");
    expect(history_names(lost) == history_names(closed) && history_names(lost).size() == 2,
           "a window that lost rendering records the same history as a closed window");
}
} // namespace

void verify_exit_plan_scope()
{
    verify_plan_rows();
    verify_render_steps();
    verify_render_step_fold();
    verify_unsaved_count();
    verify_rendering_lost_session();
}
} // namespace nenenib::tests
