#include "InputLinePromptText.hpp"

#include "UiMessage.hpp"
#include "UiTexts.hpp"

#include <utility>

namespace nenenib::ui::win32
{
std::string prompt_text(core::InputLinePrompt prompt, std::string_view detail,
                        core::DisplayLanguage language)
{
    switch (prompt)
    {
    case core::InputLinePrompt::ex:
        return ":";
    case core::InputLinePrompt::palette:
    // `:s///c` の問いは文がそのまま Vim の文言（ADR 0168 の決定 6）。
    case core::InputLinePrompt::substitute_confirm:
    // ごみ箱の問い（#1014）も文がそのまま問い。
    case core::InputLinePrompt::explorer_trash_confirm:
        return {};
    // エクスプローラーの面の `/` `?` も同じ文字（#2119 の段 1・入力行の見た目は 1 つ）。
    case core::InputLinePrompt::search_forward:
    case core::InputLinePrompt::explorer_forward:
        return "/";
    case core::InputLinePrompt::search_backward:
    case core::InputLinePrompt::explorer_backward:
        return "?";
    // 通常モードの検索と行へ移動（ADR 0174 の決定 3）。
    case core::InputLinePrompt::find:
        return std::string(core::ui_text(core::UiMessage::prompt_find, language));
    case core::InputLinePrompt::go_to_line:
        return std::string(core::ui_text(core::UiMessage::prompt_go_to_line, language));
    // 置換の 2 段目は検索語を添える（ADR 0174 の結果「置換後 (abc): 」）。
    // イージーモーションの 1 文字の入力行（ADR 0163 の決定 4）。
    case core::InputLinePrompt::jump_character:
        return std::string(core::ui_text(core::UiMessage::prompt_jump_character, language));
    // 名前の変更の「新しい名前: 」（#2004・ADR 0194 の決定 7）。
    case core::InputLinePrompt::rename:
    // エクスプローラーの名前の変更も同じ「新しい名前: 」（#1014）。
    case core::InputLinePrompt::explorer_rename:
        return std::string(core::ui_text(core::UiMessage::prompt_rename, language));
    // エクスプローラーの「新しいファイル: 」「新しいフォルダ: 」（#1014）。
    case core::InputLinePrompt::explorer_new_file:
        return std::string(core::ui_text(core::UiMessage::prompt_new_file, language));
    case core::InputLinePrompt::explorer_new_folder:
        return std::string(core::ui_text(core::UiMessage::prompt_new_folder, language));
    // Emmet で包む省略記法（#2473）。
    case core::InputLinePrompt::wrap_abbreviation:
        return std::string(core::ui_text(core::UiMessage::prompt_wrap_abbreviation, language));
    case core::InputLinePrompt::replace_with:
        return detail.empty()
                   ? std::string(core::ui_text(core::UiMessage::prompt_replace_with, language))
                   : core::ui_text_filled(core::UiMessage::prompt_replace_with_pattern, language,
                                          {detail});
    }
    std::unreachable();
}
} // namespace nenenib::ui::win32
