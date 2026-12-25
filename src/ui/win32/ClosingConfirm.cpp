#include "ClosingConfirm.hpp"

#include "SaveQuestion.hpp"
#include "SaveStep.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace nenenib::ui::win32
{
namespace
{
// 1 回聞いて一歩進む。終わり方が決まれば値、まだ未保存で聞き直すなら値なし。
[[nodiscard]] std::optional<LostTabEnd> asked_once(const ClosingHooks &hooks, SaveQuestion question)
{
    switch (save_step(question, hooks.ask(question)))
    {
    case SaveStep::save:
        hooks.save();
        return std::nullopt;
    case SaveStep::save_elsewhere:
        hooks.save_elsewhere();
        return std::nullopt;
    case SaveStep::close_discarding:
        return LostTabEnd::discarded;
    case SaveStep::stay:
    case SaveStep::close_keeping:
        // 箱を出せなかった。閉じるが捨てたことにせず、自動退避を残す（ADR 0137 の決定 5）。
        return LostTabEnd::kept;
    }
    std::unreachable();
}
} // namespace

bool confirm_closing_tab(const ClosingHooks &hooks)
{
    if (hooks.saved())
    {
        return true;
    }
    const SaveQuestion question =
        hooks.save_refused() ? SaveQuestion::nibrc_errors : SaveQuestion::unsaved;
    switch (save_step(question, hooks.ask(question)))
    {
    case SaveStep::close_discarding:
        return true;
    case SaveStep::stay:
    case SaveStep::close_keeping:
    case SaveStep::save_elsewhere:
        return false;
    case SaveStep::save:
        // 保存に失敗したか取り消したときは、まだ未保存のままなので続けない。
        hooks.save();
        return hooks.saved();
    }
    std::unreachable();
}

LostTabEnd confirm_lost_rendering_tab(const ClosingHooks &hooks)
{
    // 保存に失敗したか保存先を選ばなかったときは、理由（announce の箱）を見せた後でもう一度聞く。
    while (!hooks.saved())
    {
        const bool refused = hooks.save_refused();
        if (refused && hooks.keep_draft())
        {
            return LostTabEnd::kept;
        }
        const auto end = asked_once(hooks, refused ? SaveQuestion::nibrc_errors_lost
                                                   : SaveQuestion::rendering_lost);
        if (end.has_value())
        {
            return end.value();
        }
    }
    return LostTabEnd::saved;
}

void note_lost_tab(LostTabs &lost, LostTabEnd end, application::AutosaveId tab)
{
    switch (end)
    {
    case LostTabEnd::saved:
        return;
    case LostTabEnd::discarded:
        lost.discarded.push_back(tab);
        return;
    case LostTabEnd::kept:
        lost.kept = true;
        return;
    }
    std::unreachable();
}

application::EndSession leaving_session(application::SessionEnd reason, const LostTabs &lost,
                                        bool unsaved,
                                        std::optional<core::WindowPlacement> placement)
{
    return application::EndSession{.reason = reason,
                                   .unsaved_discarded = !lost.kept && unsaved,
                                   .placement = placement,
                                   .discarded_tabs = lost.discarded};
}

std::string elsewhere_file_name(std::string_view refused)
{
    const std::size_t name = std::min(refused.find_first_not_of('.'), refused.size());
    return std::string(refused.substr(name)) + ".txt";
}
} // namespace nenenib::ui::win32
