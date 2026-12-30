#include "SaveQuestionText.hpp"

#include "UiMessage.hpp"
#include "UiTexts.hpp"

#include <utility>

namespace nenenib::core
{
namespace
{
[[nodiscard]] UiMessage save_question_message(SaveQuestionText text) noexcept
{
    switch (text)
    {
    case SaveQuestionText::unsaved_question:
        return UiMessage::dialog_save_question;
    case SaveQuestionText::rendering_lost_question:
        return UiMessage::dialog_save_question_rendering_lost;
    case SaveQuestionText::save_button:
        return UiMessage::dialog_save_button_save;
    case SaveQuestionText::discard_button:
        return UiMessage::dialog_save_button_discard;
    case SaveQuestionText::cancel_button:
        return UiMessage::dialog_save_button_cancel;
    case SaveQuestionText::outside_changed_question:
        return UiMessage::dialog_outside_changed_question;
    case SaveQuestionText::outside_missing_question:
        return UiMessage::dialog_outside_missing_question;
    case SaveQuestionText::outside_created_question:
        return UiMessage::dialog_outside_created_question;
    case SaveQuestionText::save_elsewhere_button:
        return UiMessage::dialog_outside_button_save_elsewhere;
    case SaveQuestionText::overwrite_button:
        return UiMessage::dialog_outside_button_overwrite;
    case SaveQuestionText::reload_button:
        return UiMessage::dialog_outside_button_reload;
    case SaveQuestionText::recreate_button:
        return UiMessage::dialog_outside_button_recreate;
    case SaveQuestionText::nibrc_errors_question:
        return UiMessage::dialog_nibrc_errors_question;
    case SaveQuestionText::nibrc_fix_button:
        return UiMessage::dialog_nibrc_button_fix;
    case SaveQuestionText::nibrc_discard_button:
        return UiMessage::dialog_nibrc_button_discard;
    case SaveQuestionText::nibrc_lost_question:
        return UiMessage::dialog_nibrc_lost_question;
    }
    std::unreachable();
}
} // namespace

std::string_view save_question_text(SaveQuestionText text, DisplayLanguage language) noexcept
{
    return ui_text(save_question_message(text), language);
}
} // namespace nenenib::core
