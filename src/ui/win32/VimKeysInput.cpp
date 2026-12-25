#include "VimKeysInput.hpp"

#include "AnswerVimKeys.hpp"
#include "CloseVimKeys.hpp"
#include "FocusVimKeysAnswer.hpp"
#include "ScrollVimKeys.hpp"
#include "VimKeysChoice.hpp"
#include "VimKeysPanel.hpp"

#include <utility>

namespace nenenib::ui::win32
{
namespace
{
[[nodiscard]] core::VimKeysChoice other_answer(core::VimKeysChoice focused) noexcept
{
    return core::follows_windows_keys(focused) ? core::VimKeysChoice::vim
                                               : core::VimKeysChoice::windows;
}

// 送りの鍵の行き先（送りの鍵でなければ値なし）。OS の仮想キーは開いた集合（CPP-017）。
[[nodiscard]] std::optional<std::int32_t> scrolled_to(WPARAM key, std::int32_t from,
                                                      const core::VimKeysLayout &layout) noexcept
{
    switch (key)
    {
    case VK_UP:
        return core::vim_keys_scrolled(layout, from, -1);
    case VK_DOWN:
        return core::vim_keys_scrolled(layout, from, 1);
    case VK_PRIOR:
        return core::vim_keys_paged(layout, from, false);
    case VK_NEXT:
        return core::vim_keys_paged(layout, from, true);
    case VK_HOME:
        return 0;
    case VK_END:
        return layout.scroll_limit;
    default:
        return std::nullopt;
    }
}
} // namespace

std::optional<application::EditorIntent>
vim_keys_intent(const SettingsKeyPress &press, const application::VimKeysQuestion &question,
                const std::optional<core::VimKeysLayout> &layout)
{
    if (press.control)
    {
        return std::nullopt;
    }
    switch (press.key)
    {
    case VK_RETURN:
        return press.repeated ? std::nullopt
                              : std::optional<application::EditorIntent>{
                                    application::AnswerVimKeys{question.focused}};
    case VK_ESCAPE:
        return application::CloseVimKeys{};
    case VK_TAB:
        return application::FocusVimKeysAnswer{other_answer(question.focused)};
    case VK_LEFT:
        return application::FocusVimKeysAnswer{core::VimKeysChoice::vim};
    case VK_RIGHT:
        return application::FocusVimKeysAnswer{core::VimKeysChoice::windows};
    default:
        break;
    }
    if (!layout.has_value())
    {
        return std::nullopt;
    }
    const auto top = scrolled_to(press.key, question.scroll, layout.value());
    return top.has_value() && top.value() != question.scroll
               ? std::optional<application::EditorIntent>{application::ScrollVimKeys{top.value()}}
               : std::nullopt;
}

std::optional<application::EditorIntent> vim_keys_release_intent(core::VimKeysPart pressed,
                                                                 core::VimKeysPart released)
{
    if (pressed != released)
    {
        return std::nullopt;
    }
    switch (pressed)
    {
    case core::VimKeysPart::outside:
    case core::VimKeysPart::card:
        return std::nullopt;
    case core::VimKeysPart::close:
        return application::CloseVimKeys{};
    case core::VimKeysPart::vim_button:
        return application::AnswerVimKeys{core::VimKeysChoice::vim};
    case core::VimKeysPart::windows_button:
        return application::AnswerVimKeys{core::VimKeysChoice::windows};
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
