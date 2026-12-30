#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "CommandEdit.hpp"
#include "CommandInput.hpp"
#include "CommandLayout.hpp"
#include "CommandLine.hpp"
#include "CommandPalette.hpp"
#include "DisplayLanguageNames.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "DocumentByteLimit.hpp"
#include "EditBoundary.hpp"
#include "EditMode.hpp"
#include "EditorSettings.hpp"
#include "ExAddress.hpp"
#include "ExAddressBase.hpp"
#include "ExDocumentRequest.hpp"
#include "ExDocumentValues.hpp"
#include "ExEvaluationFailure.hpp"
#include "ExLineRequest.hpp"
#include "ExLineVerb.hpp"
#include "ExLinesRequest.hpp"
#include "ExMapCommand.hpp"
#include "ExMapRequest.hpp"
#include "ExMapVerb.hpp"
#include "ExRange.hpp"
#include "ExResult.hpp"
#include "ExSettingsOf.hpp"
#include "ExTabRequest.hpp"
#include "ExTabVerb.hpp"
#include "FindPhase.hpp"
#include "FindState.hpp"
#include "FinderPreview.hpp"
#include "FontFamilies.hpp"
#include "GoToLineInput.hpp"
#include "InputLinePrompt.hpp"
#include "LiteralPattern.hpp"
#include "Offset.hpp"
#include "OffsetRange.hpp"
#include "PaletteLayout.hpp"
#include "PaletteMarks.hpp"
#include "QuantityText.hpp"
#include "ResolvedLanguage.hpp"
#include "SearchLine.hpp"
#include "StatusBarLayout.hpp"
#include "SubstituteAll.hpp"
#include "SubstituteAnswer.hpp"
#include "SubstituteFailure.hpp"
#include "SubstituteQuestion.hpp"
#include "SubstituteReply.hpp"
#include "TextPosition.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSounds.hpp"
#include "UiMessage.hpp"
#include "Utf8.hpp"
#include "VimCharacter.hpp"
#include "VimCommandMotion.hpp"
#include "VimDocumentCommand.hpp"
#include "VimKey.hpp"
#include "VimKeySource.hpp"
#include "VimMatchOrigin.hpp"
#include "VimMode.hpp"
#include "VimPattern.hpp"
#include "VimRecordedKeys.hpp"
#include "VimRepeatFailure.hpp"
#include "VimSearchNotice.hpp"
#include "VimSearchNoticeKind.hpp"
#include "VimSearchPattern.hpp"
#include "VimSpecialKey.hpp"
#include "VimStep.hpp"
#include "VimStepSource.hpp"
#include "VimWordMotion.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
using detail::CommandWindow;
using detail::measured;

namespace
{
// 入力行の編集のうち履歴を歩く 2 つ（#725）。写し先が足りなければコンパイルが落ちる（CPP-002）。
[[nodiscard]] constexpr bool recalls_history(core::CommandEdit edit) noexcept
{
    switch (edit)
    {
    case core::CommandEdit::history_previous:
    case core::CommandEdit::history_next:
    case core::CommandEdit::history_older:
    case core::CommandEdit::history_newer:
        return true;
    case core::CommandEdit::left:
    case core::CommandEdit::right:
    case core::CommandEdit::home:
    case core::CommandEdit::end:
    case core::CommandEdit::backspace:
    case core::CommandEdit::erase:
    case core::CommandEdit::erase_word:
    case core::CommandEdit::erase_to_start:
    case core::CommandEdit::complete_next:
    case core::CommandEdit::complete_previous:
    case core::CommandEdit::page_previous:
    case core::CommandEdit::page_next:
    case core::CommandEdit::list_first:
    case core::CommandEdit::list_last:
    case core::CommandEdit::line_start:
    case core::CommandEdit::line_end:
    case core::CommandEdit::word_left:
    case core::CommandEdit::word_right:
    case core::CommandEdit::register_paste:
    case core::CommandEdit::cursor_big_word:
        return false;
    }
    std::unreachable();
}

// Vim の入力行（`:` `/` `?`）だけの編集（c_CTRL-W と c_CTRL-U・#1550、c_CTRL-B c_CTRL-E・語の
// 左右・c_CTRL-P c_CTRL-N・c_CTRL-R・#2192）。通常モードの「検索: 」「置換後: 」「行: 」と Ctrl+P
// の面は Windows の標準のまま、この鍵で何もしない（D82）。
[[nodiscard]] constexpr bool vim_line_only(core::CommandEdit edit) noexcept
{
    switch (edit)
    {
    case core::CommandEdit::erase_word:
    case core::CommandEdit::erase_to_start:
    case core::CommandEdit::line_start:
    case core::CommandEdit::line_end:
    case core::CommandEdit::word_left:
    case core::CommandEdit::word_right:
    case core::CommandEdit::history_older:
    case core::CommandEdit::history_newer:
    case core::CommandEdit::register_paste:
    case core::CommandEdit::cursor_big_word:
        return true;
    case core::CommandEdit::left:
    case core::CommandEdit::right:
    case core::CommandEdit::home:
    case core::CommandEdit::end:
    case core::CommandEdit::backspace:
    case core::CommandEdit::erase:
    case core::CommandEdit::complete_next:
    case core::CommandEdit::complete_previous:
    case core::CommandEdit::page_previous:
    case core::CommandEdit::page_next:
    case core::CommandEdit::list_first:
    case core::CommandEdit::list_last:
    case core::CommandEdit::history_previous:
    case core::CommandEdit::history_next:
        return false;
    }
    std::unreachable();
}

// 行数が変わるときだけ替えた入力（同じなら無し・写しを作らない）。行数は出どころの置き方で変わる
// （below は最大 5 行・ADR 0189 の決定 1）。
[[nodiscard]] std::optional<CommandInput>
fitted_rows(const core::CommandPalette &palette, CommandWindow window, core::FinderPreview chosen)
{
    const auto [width, height, dpi] = window;
    const auto placement = core::palette_placement(palette.scope(), chosen);
    const auto rows = measured(window) ? core::palette_window_rows(width, height, dpi, placement)
                                       : core::palette_row_limit;
    if (std::max(rows, std::size_t{1}) == palette.visible())
    {
        return std::nullopt;
    }
    return CommandInput{palette.with_visible(rows)};
}

[[nodiscard]] std::optional<CommandInput>
fitted_rows(const core::CommandLine &line, CommandWindow window, core::FinderPreview /*chosen*/)
{
    const auto [width, height, dpi] = window;
    const auto rows = measured(window)
                          ? core::command_layout(core::status_bar_layout(width, height, dpi), dpi,
                                                 core::command_completion_row_limit)
                                .visible_rows
                          : core::command_completion_row_limit;
    if (std::max(rows, std::size_t{1}) == line.completion_rows())
    {
        return std::nullopt;
    }
    return CommandInput{line.with_completion_rows(rows)};
}

[[nodiscard]] std::optional<CommandInput> fitted_rows(const core::SearchLine & /*line*/,
                                                      CommandWindow /*window*/,
                                                      core::FinderPreview /*chosen*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<CommandInput> fitted_rows(const SubstituteQuestion & /*question*/,
                                                      CommandWindow /*window*/,
                                                      core::FinderPreview /*chosen*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<CommandInput> fitted_rows(const JumpCharacter & /*line*/,
                                                      CommandWindow /*window*/,
                                                      core::FinderPreview /*chosen*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<CommandInput> fitted_rows(const TrashQuestion & /*question*/,
                                                      CommandWindow /*window*/,
                                                      core::FinderPreview /*chosen*/)
{
    return std::nullopt;
}

// Vim の `/` `?` の入力行か（engine の検索の待ちを持つ）。写し先が足りなければ落ちる（CPP-002）。
[[nodiscard]] constexpr bool vim_search_prompt(core::InputLinePrompt prompt) noexcept
{
    switch (prompt)
    {
    case core::InputLinePrompt::search_forward:
    case core::InputLinePrompt::search_backward:
        return true;
    case core::InputLinePrompt::find:
    case core::InputLinePrompt::replace_with:
    case core::InputLinePrompt::go_to_line:
    case core::InputLinePrompt::ex:
    case core::InputLinePrompt::palette:
    case core::InputLinePrompt::substitute_confirm:
    case core::InputLinePrompt::jump_character:
    case core::InputLinePrompt::rename:
    case core::InputLinePrompt::wrap_abbreviation:
    case core::InputLinePrompt::explorer_forward:
    case core::InputLinePrompt::explorer_backward:
    case core::InputLinePrompt::explorer_new_file:
    case core::InputLinePrompt::explorer_new_folder:
    case core::InputLinePrompt::explorer_rename:
    case core::InputLinePrompt::explorer_trash_confirm:
        return false;
    }
    std::unreachable();
}

// Vim の入力行（`:` `/` `?`）の Delete は Vim の
// c_<Del>（cmdline_erase_chars・#1325）。キャレットの 下の文字を消し、行末では手前の 1
// 文字を消す（Backspace と同じ・空の行では取消になる）。 ほかの入力行（通常モードの「検索: 」「行:
// 」と面）の Delete は今のまま（ADR 0065 の決定 6）。
[[nodiscard]] core::CommandEdit vim_line_edit(const core::InputLineView &line,
                                              core::CommandEdit edit) noexcept
{
    const bool vim_line =
        line.prompt == core::InputLinePrompt::ex || vim_search_prompt(line.prompt);
    if (edit == core::CommandEdit::erase && vim_line && line.caret.value >= line.text.size())
    {
        return core::CommandEdit::backspace;
    }
    return edit;
}

// Tab の巡回の途中の Ctrl-P / Ctrl-N は前・次の候補（Vim 9.1 の c_CTRL-P c_CTRL-N は 'wildchar' で
// 候補が 2 つ以上出た後なら候補を選ぶ・wildmenu の有無に依らない・候補が 1 つなら履歴・#2192 の
// 実測）。ほかの行と巡回の外は履歴のまま。
[[nodiscard]] core::CommandEdit cycled_history_edit(const CommandInput &input,
                                                    core::CommandEdit edit)
{
    const bool older = edit == core::CommandEdit::history_older;
    if (!older && edit != core::CommandEdit::history_newer)
    {
        return edit;
    }
    const auto *const line = std::get_if<core::CommandLine>(&input);
    if (line == nullptr || !line->cycles_completions())
    {
        return edit;
    }
    return older ? core::CommandEdit::complete_previous : core::CommandEdit::complete_next;
}

// Vim モードで一覧から「置換」を選んだときの `:` の前置き（ADR 0174 の決定 2）。
constexpr std::string_view vim_replace_prefix = "%s/";
// 置換の起点を戻す幅・字の途中の起点の先を読む幅（UTF-8 の 1 コードポイントの最大のバイト数）。
constexpr std::size_t code_point_bytes = 4;

// 入力行の編集を打つ Vim の特殊鍵（ADR 0048 の決定 8・#1528・#2192）。録画（recorded_edit_key）は
// 編集 → 鍵、再生（command_key）は鍵 → 編集（command_edit_of）を引く。どちらも default の無い
// switch で、CommandEdit か VimSpecialKey に値を足すとコンパイルが落ちる（CPP-002）。2 つが同じ
// 対を書いていることは下の static_assert が縛る。Vim は入力行の鍵もそのまま録り、上下は `<Up>`
// `<Down>`（再生でも履歴を引く）。`<Del>` は窓の Delete と同じ写し（Vim の c_<Del> は
// accept(EditCommand) が決める・#1325）。Tab（complete_next）は文字の Tab として録り（再生では
// 'wildchar' が効かず Tab が入る）、Shift+Tab と語の左右（`<S-Left>` `<C-Left>` など）は Nib の鍵の
// 表に無いので録らない。一覧の頁と端は面だけの編集で、`:` の行には届かない。
[[nodiscard]] constexpr std::optional<core::VimSpecialKey>
edit_key_of(core::CommandEdit edit) noexcept
{
    using core::CommandEdit;
    using core::VimSpecialKey;
    switch (edit)
    {
    case CommandEdit::left:
        return VimSpecialKey::arrow_left;
    case CommandEdit::right:
        return VimSpecialKey::arrow_right;
    case CommandEdit::home:
        return VimSpecialKey::home;
    case CommandEdit::end:
        return VimSpecialKey::end;
    case CommandEdit::backspace:
        return VimSpecialKey::backspace;
    case CommandEdit::erase:
        return VimSpecialKey::delete_key;
    case CommandEdit::erase_word:
        return VimSpecialKey::control_w;
    case CommandEdit::erase_to_start:
        return VimSpecialKey::control_u;
    case CommandEdit::history_previous:
        return VimSpecialKey::arrow_up;
    case CommandEdit::history_next:
        return VimSpecialKey::arrow_down;
    case CommandEdit::line_start:
        return VimSpecialKey::control_b;
    case CommandEdit::line_end:
        return VimSpecialKey::control_e;
    case CommandEdit::history_older:
        return VimSpecialKey::control_p;
    case CommandEdit::history_newer:
        return VimSpecialKey::control_n;
    case CommandEdit::register_paste:
        return VimSpecialKey::control_r;
    case CommandEdit::cursor_big_word:
        return VimSpecialKey::control_a;
    case CommandEdit::complete_next:
    case CommandEdit::complete_previous:
    case CommandEdit::page_previous:
    case CommandEdit::page_next:
    case CommandEdit::list_first:
    case CommandEdit::list_last:
    case CommandEdit::word_left:
    case CommandEdit::word_right:
        return std::nullopt;
    }
    std::unreachable();
}

// 再生の特殊鍵が入力行でする編集（edit_key_of の逆）。入力行に意味の無い鍵は値なし。Enter と Esc は
// command_key が先に受け、`Ctrl-O` は `Ctrl-R` の待ちの中でだけ意味を持つ（register_key）。
[[nodiscard]] constexpr std::optional<core::CommandEdit>
command_edit_of(core::VimSpecialKey key) noexcept
{
    using core::CommandEdit;
    using core::VimSpecialKey;
    switch (key)
    {
    case VimSpecialKey::arrow_left:
        return CommandEdit::left;
    case VimSpecialKey::arrow_right:
        return CommandEdit::right;
    case VimSpecialKey::home:
        return CommandEdit::home;
    case VimSpecialKey::end:
        return CommandEdit::end;
    case VimSpecialKey::backspace:
        return CommandEdit::backspace;
    case VimSpecialKey::delete_key:
        return CommandEdit::erase;
    case VimSpecialKey::control_w:
        return CommandEdit::erase_word;
    case VimSpecialKey::control_u:
        return CommandEdit::erase_to_start;
    case VimSpecialKey::arrow_up:
        return CommandEdit::history_previous;
    case VimSpecialKey::arrow_down:
        return CommandEdit::history_next;
    case VimSpecialKey::control_b:
        return CommandEdit::line_start;
    case VimSpecialKey::control_e:
        return CommandEdit::line_end;
    case VimSpecialKey::control_p:
        return CommandEdit::history_older;
    case VimSpecialKey::control_n:
        return CommandEdit::history_newer;
    case VimSpecialKey::control_r:
        return CommandEdit::register_paste;
    case VimSpecialKey::control_a:
        return CommandEdit::cursor_big_word;
    case VimSpecialKey::escape:
    case VimSpecialKey::enter:
    case VimSpecialKey::page_up:
    case VimSpecialKey::page_down:
    case VimSpecialKey::control_d:
    case VimSpecialKey::control_f:
    case VimSpecialKey::control_v:
    case VimSpecialKey::control_x:
    case VimSpecialKey::control_o:
    case VimSpecialKey::control_y:
    case VimSpecialKey::control_t:
        return std::nullopt;
    }
    std::unreachable();
}

// 2 つの switch が同じ対を書いているか（片方だけに行を足すと落ちる）。数え上げの端は最後の値。
[[nodiscard]] constexpr bool edit_keys_agree() noexcept
{
    for (std::uint8_t value = 0; value <= std::to_underlying(core::CommandEdit::cursor_big_word);
         ++value)
    {
        const auto edit = static_cast<core::CommandEdit>(value);
        const auto key = edit_key_of(edit);
        if (key.has_value() && command_edit_of(key.value()) != std::optional{edit})
        {
            return false;
        }
    }
    for (std::uint8_t value = 0; value <= std::to_underlying(core::VimSpecialKey::control_t);
         ++value)
    {
        const auto key = static_cast<core::VimSpecialKey>(value);
        const auto edit = command_edit_of(key);
        if (edit.has_value() && edit_key_of(edit.value()) != std::optional{key})
        {
            return false;
        }
    }
    return true;
}
static_assert(edit_keys_agree(), "edit_key_of and command_edit_of write the same pairs");

[[nodiscard]] std::optional<core::VimKey> recorded_edit_key(core::CommandEdit edit) noexcept
{
    if (edit == core::CommandEdit::complete_next)
    {
        return core::VimKey{core::VimCharacter{U'\t'}};
    }
    const auto key = edit_key_of(edit);
    if (!key.has_value())
    {
        return std::nullopt;
    }
    return core::VimKey{key.value()};
}

// 入力行へ入った文字列（打った文字・IME の確定・Ctrl+V の貼り付け）を 1 コードポイント 1 鍵に。
[[nodiscard]] std::vector<core::VimKey> typed_character_keys(std::string_view utf8)
{
    std::vector<core::VimKey> keys;
    core::Offset at{0};
    while (at.value < utf8.size())
    {
        keys.emplace_back(core::VimCharacter{core::code_point_at(utf8, at)});
        at = core::next_code_point(utf8, at);
    }
    return keys;
}

// `:s///c` の問いの答えの文字（Vim の do_sub の typed・ADR 0168 の決定 6）。表に無い文字は答えに
// ならず問いを続ける（Vim の `^E` `^Y` の窓の送りは段 2a で受けない）。
constexpr std::array<std::pair<char32_t, core::SubstituteReply>, 5> substitute_replies{{
    {U'y', core::SubstituteReply::yes},
    {U'n', core::SubstituteReply::no},
    {U'a', core::SubstituteReply::all},
    {U'q', core::SubstituteReply::quit},
    {U'l', core::SubstituteReply::last},
}};

[[nodiscard]] std::optional<core::SubstituteReply> substitute_reply_of(char32_t code) noexcept
{
    for (const auto &[letter, reply] : substitute_replies)
    {
        if (letter == code)
        {
            return reply;
        }
    }
    return std::nullopt;
}

// `:s///c` の問いを開いたまま受ける意図（ADR 0168 の決定 6）。答えを運ぶ入力行の意図（文字・Esc・
// Enter・行の編集・貼り付け）と、入力行が捨てる Vim の鍵と、使う人の操作ではない意図（合図・窓の
// 寸法・外観・帯の hover・is_signal を含む not_user_operation の 1 本）。これ以外の意図（窓を
// 閉じる・タブの切り替え・開く・Ctrl+P・クリック・モードの切り替え…）は、受ける前に問いを `q` と
// 同じに終える。
[[nodiscard]] bool keeps_question(const EditorIntent &intent) noexcept
{
    return detail::not_user_operation(intent) || std::holds_alternative<CommandText>(intent) ||
           std::holds_alternative<CancelCommand>(intent) ||
           std::holds_alternative<SubmitCommand>(intent) ||
           std::holds_alternative<EditCommand>(intent) ||
           std::holds_alternative<PasteCommand>(intent) ||
           std::holds_alternative<VimKeyPress>(intent);
}

// Ex の答えが行を書き換える命令（`:s` の族・`:d` `:y`・`:g`・ADR 0168）なら、engine の 1 歩の
// 出どころ。ほかの答えは値なし。
[[nodiscard]] std::optional<VimStepSource> line_edit_source(const core::ExResult &result)
{
    if (result.substitute.has_value())
    {
        return VimStepSource{result.substitute.value()};
    }
    if (result.lines.has_value())
    {
        return VimStepSource{result.lines.value()};
    }
    return result.global.has_value() ? std::optional{VimStepSource{result.global.value()}}
                                     : std::nullopt;
}

// Ex の答えがキャレットを跳ばす行（範囲だけの行 `:N` `:$` `:+2` `:'a` `:1,3` `:.,.+N`・#2048）。
// 跳ばない命令は値なし。`:'<,'>`（番地の無い要求）も engine へ渡し、動かさないのは engine の
// vim_line_jumped と vim_command_operated の 1 か所（R16 の R1）。
[[nodiscard]] std::optional<core::ExLineRequest> jumped_line(const core::ExResult &result)
{
    return result.line;
}

// Ex の答えが engine の 1 歩（行を書き換える命令か、範囲だけの行の跳び）なら、その出どころ。
// 跳びも engine が番地を行に解き、E16・E20 の断りは再生を打ち切る（#2048）。
[[nodiscard]] std::optional<VimStepSource> engine_source(const core::ExResult &result)
{
    auto edit = line_edit_source(result);
    if (edit.has_value())
    {
        return edit;
    }
    const auto line = jumped_line(result);
    return line.has_value() ? std::optional{VimStepSource{line.value_or(core::ExLineRequest{})}}
                            : std::nullopt;
}
} // namespace

// 今の鍵が打った鍵か（再生の中でも `map` の右辺でも :normal!（press_vim_keys が出どころを mapped
// にする）でもない・Vim の KeyTyped）。
bool EditorController::keys_typed() const noexcept
{
    return !replay_depth_.has_value() && core::vim_key_recorded_in_macro(unit_source_);
}

bool EditorController::records_command_line() const noexcept
{
    const auto &input = state_.command_input();
    return state_.mode() == core::EditMode::vim && input.has_value() &&
           std::holds_alternative<core::CommandLine>(input.value()) &&
           state_.vim().macro_recording.has_value() && keys_typed();
}

void EditorController::note_command_key() noexcept
{
    if (keys_typed())
    {
        command_line_typed_ = true;
    }
}

// 録画中に打った `:` で Ex の行が開いたら、`:` を積む前の録画を覚える（#1569 の
// L1）。確定（`<CR>`） と Esc（`<Esc>`）と空の行の
// Backspace（`<BS>`）は鍵を積んで覚えを消し、それ以外（Ctrl+P・
// タブの一覧・クリック・タブの切り替え）で行が捨てられたら settle_vim_line が録画を戻す。
void EditorController::note_recorded_line()
{
    recorded_line_.reset();
    const auto &recording = state_.vim().macro_recording;
    if (!records_command_line() || !recording.has_value())
    {
        return;
    }
    auto keys = recording.value().keys.owned_keys();
    if (!keys.empty())
    {
        keys.pop_back();
    }
    recorded_line_ = core::VimRecordedKeys::from(keys);
}

void EditorController::record_command_keys(std::span<const core::VimKey> keys)
{
    if (!records_command_line())
    {
        return;
    }
    auto vim = state_.vim();
    core::vim_macro_typed(vim, keys);
    state_ = state_.with_vim(std::move(vim));
}

bool EditorController::command_line_active() const noexcept
{
    return state_.command_input().has_value();
}

bool EditorController::find_line_active() const noexcept
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return false;
    }
    const auto *line = std::get_if<core::SearchLine>(&input.value());
    return line != nullptr && (line->prompt() == core::InputLinePrompt::find ||
                               line->prompt() == core::InputLinePrompt::replace_with);
}

std::optional<core::InputLineView> EditorController::command_line_view() const
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return std::nullopt;
    }
    auto view = input_line_of(input.value());
    // 「置換後: 」は 2 つの欄を同時に見せられないので、検索語をプロンプトに添える（ADR 0174
    // の結果）。
    if (view.prompt == core::InputLinePrompt::replace_with)
    {
        view.prompt_detail = state_.find().pattern;
    }
    return view;
}

bool EditorController::vim_command_line_active() const noexcept
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return false;
    }
    const auto prompt = input_line_prompt_of(input.value());
    return prompt == core::InputLinePrompt::ex || vim_search_prompt(prompt);
}

void EditorController::accept(const CommandText &intent)
{
    const auto &input = state_.command_input();
    if (!input.has_value() || answered_question(intent.utf8) || answered_jump(intent.utf8) ||
        answered_trash(intent.utf8))
    {
        return;
    }
    // `Ctrl-R` の後の最初の文字はレジスタの名前で、残りはふつうに打った文字（#2192）。
    if (state_.command_register_wait() && !intent.utf8.empty())
    {
        const auto rest = core::next_code_point(intent.utf8, core::Offset{0});
        static_cast<void>(register_key(
            core::VimKey{core::VimCharacter{core::code_point_at(intent.utf8, core::Offset{0})}}));
        if (rest.value < intent.utf8.size())
        {
            accept(CommandText{intent.utf8.substr(rest.value)});
        }
        return;
    }
    note_command_key();
    // 録画していなければ鍵の列を作らない（入力行と面の 1 打鍵ごとに確保しない・レビュー L1）。
    if (records_command_line())
    {
        record_command_keys(typed_character_keys(intent.utf8));
    }
    inserted_command_text(intent.utf8);
}

void EditorController::inserted_command_text(std::string_view utf8)
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return;
    }
    auto next = inserted_command(input.value(), utf8);
    if (!next)
    {
        state_ = state_.with_command_message(core::ex_failure_message(next.error()));
        return;
    }
    const bool overflowed = overflows_command(next.value());
    state_ = state_.with_command_input(std::move(next).value());
    // あふれた行は持ったまま、超えた所で知らせる（確定は丸ごと断る・#1568）。
    if (overflowed)
    {
        state_ = state_.with_command_message(core::ex_failure_message(core::ExFailure::too_long));
    }
    reach_font_families();
    update_search_preview();
}

void EditorController::accept(const EditCommand &intent)
{
    const auto &input = state_.command_input();
    // `:s///c` の問いの行の編集（矢印・Backspace・Delete・上下）は答えではない（Vim は無視する）。
    // 行の種類が受けない編集は rerouted_edit が受け持つ（どちらも行の鍵を数えない）。
    if (!input.has_value() || substitute_question() != nullptr || declined_trash() ||
        rerouted_edit(intent))
    {
        return;
    }
    note_command_key();
    const auto recorded = recorded_edit_key(intent.edit);
    if (recorded.has_value())
    {
        record_command_keys(std::span<const core::VimKey>{&recorded.value(), 1U});
    }
    // 空の入力行の Backspace は取消（Ex と検索で同じ・ADR 0032 の決定 1）。
    // 設定一覧は候補を出したまま残る。
    const bool palette = std::holds_alternative<core::CommandPalette>(input.value());
    core::CommandEdit edit = intent.edit;
    if (!palette)
    {
        const auto line = input_line_of(input.value());
        edit = cycled_history_edit(input.value(), vim_line_edit(line, intent.edit));
        if (line.text.empty() && edit == core::CommandEdit::backspace)
        {
            recorded_line_.reset();
            cancel_command_input();
            return;
        }
    }
    const bool overflowed = overflows_command(input.value());
    CommandInput next =
        recalls_history(edit)
            ? recalled_command(input.value(), state_.ex_history(), state_.search_history(), edit)
            : edited_command(input.value(), edit, state_.settings().font_size);
    const bool fits = !overflows_command(next);
    state_ = state_.with_command_input(std::move(next));
    // Backspace などで上限の内へ戻れば、あふれの知らせを消す（そのまま確定できる・#1568）。
    if (overflowed && fits)
    {
        state_ = state_.with_command_message(std::nullopt);
    }
    reach_font_families();
    update_search_preview();
}

bool EditorController::rerouted_edit(const EditCommand &intent)
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return false;
    }
    // `Ctrl-R` の後の編集の鍵はレジスタの名前の側（Ctrl+W は語・Ctrl+R は待ちを続ける・#2192）。
    if (state_.command_register_wait())
    {
        static_cast<void>(register_key(recorded_edit_key(intent.edit)));
        return true;
    }
    const auto prompt = input_line_prompt_of(input.value());
    const bool vim_line = prompt == core::InputLinePrompt::ex || vim_search_prompt(prompt);
    if (vim_line_only(intent.edit) && !vim_line)
    {
        return true;
    }
    // `Ctrl-R` は次の鍵（レジスタの名前）を待つ（Vim の c_CTRL-R・#2192）。行の文字は変えない。
    if (intent.edit == core::CommandEdit::register_paste)
    {
        note_command_key();
        constexpr core::VimKey control_r{core::VimSpecialKey::control_r};
        record_command_keys(std::span<const core::VimKey>{&control_r, 1U});
        state_ = state_.with_command_register_wait(true);
        return true;
    }
    // Vim の `/` `?` の Tab は文字の Tab（Vim の nextwild は検索の行に補完が無く、Tab をふつうの
    // 文字として入れる・#1643）。打った文字と同じ口で入れ、録画も文字の鍵で録る。
    if (intent.edit == core::CommandEdit::complete_next && vim_search_prompt(prompt))
    {
        accept(CommandText{std::string{"\t"}});
        return true;
    }
    return false;
}

std::optional<core::VimRepeatFailure> EditorController::recalled_key(core::CommandEdit direction)
{
    const auto &input = state_.command_input();
    if (input.has_value() && cycled_history_edit(input.value(), direction) != direction)
    {
        accept(EditCommand{direction});
        return std::nullopt;
    }
    const bool moves = input.has_value() && recalls_command(input.value(), state_.ex_history(),
                                                            state_.search_history(), direction);
    accept(EditCommand{direction});
    if (moves)
    {
        return std::nullopt;
    }
    return core::VimRepeatFailure::not_moved;
}

// 入力行での特殊鍵の写し（ADR 0048 の決定 8）。窓と同じ EditCommand の写しで、編集は
// command_edit_of から引き、入力行に意味の無い鍵は捨てる。再生の中の <Esc> は Vim の
// c_<Esc> と同じに確定する。`Ctrl-R` の後の鍵はレジスタの名前の側（#2192）。
std::optional<core::VimRepeatFailure> EditorController::command_key(core::VimSpecialKey key)
{
    if (state_.command_register_wait())
    {
        return register_key(core::VimKey{key});
    }
    if (key == core::VimSpecialKey::enter)
    {
        return confirmed_command();
    }
    if (key == core::VimSpecialKey::escape)
    {
        if (replay_depth_.has_value())
        {
            return submitted_command();
        }
        accept(CancelCommand{});
        return std::nullopt;
    }
    const auto edit = command_edit_of(key);
    if (!edit.has_value())
    {
        return std::nullopt;
    }
    // 上下と Ctrl-P / Ctrl-N は窓と同じ履歴の前・次（Vim の再生の `<Up>` も履歴を引く・#1528 の
    // 実測）。
    if (recalls_history(edit.value()))
    {
        return recalled_key(edit.value());
    }
    accept(EditCommand{edit.value()});
    return std::nullopt;
}

// `Ctrl-R` の後の 1 鍵（Vim の c_CTRL-R・ex_getln.c の cmdline_paste・#2192 の実測）。`Ctrl-R` と
// `Ctrl-O` は文字どおりの形（c_CTRL-R_CTRL-R・c_CTRL-R_CTRL-O）の待ちを続ける（Nib の入力行は制御
// 文字を持たないので、差し込む本文は同じ）。`Ctrl-F` `Ctrl-P`（カーソルの下のファイル名・'path' で
// 探した名前）は Nib がファイル名を探さないので、Vim の「見つからない」（E446 / E447）と同じく
// 何も入れずに断る（打った鍵では待ちだけが終わり、再生では残りの鍵を捨てる・Vim 9.1 の実測
// D:/NeNeNib/scripts/20261207/2192-at-colon/results2.txt と fixture
// cmdline-keys-ctrl-r-ctrl-p-not-a-name）。名前の鍵はレジスタ、`Ctrl-W` はキャレットの語、`Ctrl-A`
// は空白で切る WORD。ほかの
// 鍵（Esc・Enter・<NL>・矢印・Backspace・名前にならない文字）は何もせず、行も閉じない。
std::optional<core::VimRepeatFailure>
EditorController::register_key(const std::optional<core::VimKey> &key)
{
    note_command_key();
    if (!key.has_value())
    {
        state_ = state_.with_command_register_wait(false);
        return std::nullopt;
    }
    record_command_keys(std::span<const core::VimKey>{&key.value(), 1U});
    const auto *const special = std::get_if<core::VimSpecialKey>(&key.value());
    if (special != nullptr &&
        (*special == core::VimSpecialKey::control_r || *special == core::VimSpecialKey::control_o))
    {
        return std::nullopt;
    }
    state_ = state_.with_command_register_wait(false);
    if (special != nullptr)
    {
        return cursor_text_pasted(*special);
    }
    const auto *const character = std::get_if<core::VimCharacter>(&key.value());
    if (character != nullptr)
    {
        register_pasted(character->code);
    }
    return std::nullopt;
}

// `Ctrl-R Ctrl-W`（語・Vim の find_ident_under_cursor の FIND_IDENT | FIND_STRING で `*` と同じ
// 1 本）と `Ctrl-R Ctrl-A`（FIND_STRING だけの WORD）。キャレットの下か同じ行の後ろに無ければ E348
// を知らせ、再生の残りを打ち切る（Vim の emsg）。
std::optional<core::VimRepeatFailure> EditorController::cursor_text_pasted(core::VimSpecialKey key)
{
    if (key == core::VimSpecialKey::control_f || key == core::VimSpecialKey::control_p)
    {
        return core::VimRepeatFailure::refused;
    }
    const bool word = key == core::VimSpecialKey::control_w;
    if (!word && key != core::VimSpecialKey::control_a)
    {
        return std::nullopt;
    }
    const auto &text = state_.text();
    const auto caret = state_.selection().caret;
    auto range = word ? core::vim_word_at(text, caret) : core::vim_big_string_at(text, caret);
    if (word && !range.has_value())
    {
        range = core::vim_string_at(text, caret);
    }
    if (!range.has_value())
    {
        state_ = state_.with_command_message(core::vim_search_message(
            core::VimSearchNotice{core::VimSearchNoticeKind::no_word_under_cursor, {}, {}}));
        return core::VimRepeatFailure::refused;
    }
    inserted_command_text(text.text_range(range.value().begin, range.value().end));
    return std::nullopt;
}

// `Ctrl-R {name}`。名前 → 本文は engine の vim_register_text_of の 1 本（INSERT の `Ctrl-r` と同じ
// register_read）。`"+` `"*` は読む直前に OS の本文の写しを置く（ADR 0051）。名前にならない鍵と
// 空のレジスタは何も入れない。複数行の本文は改行を断る今の差し込みの規則のまま（Vim は ^M
// を入れる）。
void EditorController::register_pasted(char32_t name)
{
    if (core::vim_register_names_clipboard(name))
    {
        place_vim_clipboard(false);
    }
    const auto body = core::vim_register_text_of(state_.vim(), vim_file_name(), name);
    if (!body.has_value() || body.value().empty())
    {
        return;
    }
    inserted_command_text(body.value());
}

void EditorController::place_put_clipboard(const VimStepSource &source)
{
    const auto *lines = std::get_if<core::ExLinesRequest>(&source);
    if (lines == nullptr || lines->verb != core::ExLineVerb::put_lines)
    {
        return;
    }
    if (lines->register_name.has_value() &&
        core::vim_register_names_clipboard(static_cast<char32_t>(lines->register_name.value())))
    {
        place_vim_clipboard(false);
    }
    // `:set clipboard=unnamed` の名指しの無い `:pu` は `p` と同じく無名へ置く（#2193 のレビュー
    // m5）。
    if (core::vim_put_reads_unnamed_clipboard(state_.vim(), lines->register_name))
    {
        place_vim_clipboard(true);
    }
}

void EditorController::fit_command_rows()
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return;
    }
    const CommandWindow window{window_width_, window_height_, view_geometry_.dpi};
    const auto chosen = state_.settings().finder_preview;
    auto fitted = std::visit([window, chosen](const auto &value)
                             { return fitted_rows(value, window, chosen); }, input.value());
    if (fitted.has_value())
    {
        state_ = state_.with_command_input(std::move(fitted).value());
    }
}

void EditorController::accept(const CancelCommand &)
{
    // `Ctrl-R` の後の Esc は待ちだけを終え、行は開いたまま（Vim の c_CTRL-R・#2192 の実測）。
    if (state_.command_register_wait())
    {
        static_cast<void>(register_key(core::VimKey{core::VimSpecialKey::escape}));
        return;
    }
    // `:s///c` の問いの Esc は `q` と同じ（Vim の do_sub・ADR 0168 の決定 6）。
    if (substitute_question() != nullptr)
    {
        constexpr core::VimKey escape{core::VimSpecialKey::escape};
        record_question_key(escape);
        answer_question(core::SubstituteReply::quit);
        return;
    }
    constexpr core::VimKey escape{core::VimSpecialKey::escape};
    record_command_keys(std::span<const core::VimKey>{&escape, 1U});
    recorded_line_.reset();
    cancel_command_input();
}

void EditorController::cancel_command_input()
{
    const auto &input = state_.command_input();
    // Vim の `/` `?` の取消だけ。通常モードの「検索: 」「行: 」は engine の待ちを持たない。
    const auto *line = input.has_value() ? std::get_if<core::SearchLine>(&input.value()) : nullptr;
    const bool searching = line != nullptr && vim_search_prompt(line->prompt());
    const bool ex_line =
        input.has_value() && std::holds_alternative<core::CommandLine>(input.value());
    const bool explorer_line = line != nullptr && core::explorer_search_prompt(line->prompt());
    // 入力行を閉じると preview も消えるので、戻す先を先に写す（ADR 0041 の決定 5）。
    const auto preview = state_.search_preview();
    close_command_input();
    if (preview.has_value())
    {
        restore_search_origin(preview.value().origin);
    }
    // 面の `/` `?` の取消は開いたときの行へ戻す（#2119 の段 1）。
    if (explorer_line)
    {
        restore_explorer_origin();
    }
    if (searching)
    {
        // 検索の取消は保留中のオペレータと回数も捨てる（`d/<Esc>` のあとの `x` が消すのと
        // 同じ・実測）。何を捨てるかは engine の純関数が決める（ADR 0032 の決定 1）。
        state_ = state_.with_vim(core::vim_cancelled_input(state_.vim()));
    }
    // INSERT の `Ctrl-o` の命令として開いた Ex の行と検索の行は、取り消しても命令 1 つ（ADR 0182 の
    // 決定 8）。入力行の無い取消（知らせを閉じる）と面の取消は印に触らない。
    if (searching || ex_line)
    {
        resume_vim_insert();
    }
    // `d:` の入力行の取消で残ったオペレータは、意図の出口の settle_vim_line が捨てる（#1549）。
}

bool EditorController::window_request_pending() const noexcept
{
    return state_.close_request().has_value() || state_.operation_request().has_value() ||
           state_.tab_sweep_request().has_value() || state_.closing() ||
           state_.window_quit().has_value();
}

// refusals と requested は命令の前の断りの数と窓の要求。打った鍵は窓の要求で後ろを捨てない。
bool EditorController::request_cuts_replay(std::size_t refusals, bool requested) const
{
    const bool deferred = !keys_typed() && !requested && window_request_pending();
    return refusals_ != refusals || deferred;
}

// `ZZ` `ZQ`（#2190）。engine の歩は表に行が無かったときと同じ失敗のまま返り、Ex と同じく断らず、
// 再生の中で窓の要求も立てなかったときだけ成功の歩に読み替える（`:x` `:q!` を `:` の行から流した
// ときと同じ再生の打ち切り・Vim の nv_Zet の do_cmdline_cmd）。
void EditorController::perform(const core::VimDocumentCommand &effect)
{
    const std::size_t refusals = refusals_;
    const bool requested = window_request_pending();
    run_document_request(core::ExDocumentRequest{effect.verb, std::nullopt, false});
    vim_effect_landed_ = !request_cuts_replay(refusals, requested);
}

// engine が開いた Vim の入力行（`:` `/` `?`・#1549・#1569）。確定（vim_command_operated と検索の
// 鍵）が閉じればオペレータの待ちは消え、INSERT の `Ctrl-o` の印は始め直しで進んでいる。待ちか、
// 始め直していない印が残ったまま Vim の入力行が開いていなければ、取消（Esc・Ctrl+C・空の行の
// Backspace）か、Ctrl+P・タブの一覧・クリック・タブの切り替えなどで入力行が閉じたか別の面に
// 置き換わったので、割り込みとして捨てる（Vim の clearop・ADR 0182 の決定 8）。録画中に打った
// `:` の行が確定も Esc も無く捨てられたら、`:` から後の録画を戻す（#1569 の L1）。入口ごとに
// 書かず、意図の出口のここの 1 か所で拾う。
void EditorController::settle_vim_line()
{
    if (!vim_line_open_ || vim_line_shown())
    {
        return;
    }
    vim_line_open_ = false;
    auto vim = state_.vim();
    if (recorded_line_.has_value() && vim.macro_recording.has_value())
    {
        vim.macro_recording.value().keys = recorded_line_.value();
    }
    recorded_line_.reset();
    state_ = state_.with_vim(vim.pending.has_value() || core::vim_command_paused(vim)
                                 ? core::vim_interrupted(vim)
                                 : std::move(vim));
}

// 開いている入力行が Vim の `:` の行か `/` `?` の行か（settle_vim_line が読む）。
bool EditorController::vim_line_shown() const
{
    const auto &input = state_.command_input();
    if (!input.has_value())
    {
        return false;
    }
    const auto *search = std::get_if<core::SearchLine>(&input.value());
    return std::holds_alternative<core::CommandLine>(input.value()) ||
           (search != nullptr && vim_search_prompt(search->prompt()));
}

void EditorController::accept(const PasteCommand &)
{
    // `:s///c` の問いは貼り付けを答えにしない。ごみ箱の問いは取り消す（#1014 のレビュー n-1）。
    if (!state_.command_input().has_value() || substitute_question() != nullptr || declined_trash())
    {
        return;
    }
    // `Ctrl-R` の後の Ctrl+V は名前にならない鍵（何も入れずに待ちを終える・#2192）。
    if (state_.command_register_wait())
    {
        static_cast<void>(register_key(std::nullopt));
        return;
    }
    const auto text = ports_.clipboard.read();
    if (!text)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_clipboard_unreadable));
        return;
    }
    accept(CommandText{text.value()});
}

// Ex の評価の失敗は再生（`.`・マクロ・fixture の :normal!）を打ち切る（ADR 0022 の追補 #1526・
// Vim の emsg が typeahead を捨てる）。入力行に打った後ろの鍵が本文の鍵として流れない。
std::optional<core::VimRepeatFailure> EditorController::submit(const core::CommandLine &line)
{
    // オペレータ待ちの `:`（#1549）も Ex の行も、評価の後に始め直す（ADR 0182 の決定 8・
    // `<C-o>:set so=2<CR>` `<C-o>d:5<CR>`）。評価が失敗して再生を打ち切るときも、Vim の
    // restart_edit は残るので始め直す。
    const std::string text(line.text());
    const auto failure =
        state_.vim().pending.has_value() ? operator_command(text) : evaluate_command(text);
    resume_vim_insert();
    return failure;
}

// オペレータ待ちの `:` の確定（ADR 0022 の追補 #1549・Vim の nv_colon）。Ex は 1 回だけ評価する。
// 行へ跳ぶ命令（範囲だけの行 `:N` `:$` `:+2` `:'a` `:.,.+N`）はキャレットを動かさずに行き先を
// engine へ渡し、
// オペレータの移動にする。ほかの命令は評価の答えの写し（ran_ex_result）を通し、断られたら
// （refused_operator_command）オペレータを捨てて refused を返す（再生も打ち切る）。成功なら
// operator_closed_in_place が動かないキャレットまでの空の範囲で閉じる。
std::optional<core::VimRepeatFailure> EditorController::operator_command(const std::string &text)
{
    close_command_input();
    if (text.empty())
    {
        return operator_closed_in_place(text);
    }
    const auto result = executed_ex(text);
    const auto edit = result.has_value() ? line_edit_source(result.value()) : std::nullopt;
    if (edit.has_value())
    {
        return operator_line_edited(text, edit.value());
    }
    const auto line = result.has_value() ? landing_line(result.value()) : std::nullopt;
    if (line.has_value())
    {
        return stepped_vim(VimStepSource{core::VimCommandMotion{text, line}});
    }
    if (refused_operator_command(text, result))
    {
        return core::VimRepeatFailure::refused;
    }
    return operator_closed_in_place(text);
}

// オペレータ待ちの `:s`（`d:s/a/b/`・ADR 0168 の追補 16）と `:d` `:y` `:g` `:v`（段 3a）。
// Vim は命令を先に流し、命令の前のキャレットから後のキャレットまでを exclusive な移動として
// オペレータを閉じる（`jd:s/a/X/` は `  b a` を `b X` に・`d:3d` は 3 行目を消してから
// 1 行目の頭から消した後の 3 行目の最初の非空白までを消す・実測）。命令が断られたら（E486
// ほか）オペレータを捨てて再生を打ち切る。
// 起点は命令の前の行と行頭からのバイト数のまま（Vim の oap->start は命令で動かない・上の行が
// 縮むか消えると別の本文を指す）で、命令の後の本文で行かバイト数が外にあればオペレータを
// 捨てて再生を打ち切る（Vim の nv_colon の clearopbeep・`:normal!` の続きの鍵は流れない・
// バイト数が行の長さちょうどなら外でない・実測 #1683 #1654）。起点が命令の後で字の途中に
// 落ちたとき（単位は行と行頭からのバイト数）は、`d` `c` `y` は捨てる（Vim は字を割るが Nib は
// 割らない・設計席の決め）。ほか（`>` `<` `gU` `gu` `g~`）は次のコードポイントの境目へ
// 切り上げる（Vim 9.1 の実測）。仕分けは `core::vim_pending_splits_characters`。
std::optional<core::VimRepeatFailure>
EditorController::operator_line_edited(const std::string &text, const VimStepSource &source)
{
    const core::Offset caret = state_.selection().caret;
    const core::LineNumber line = state_.text().line_containing(caret);
    const std::size_t bytes = caret.value - state_.text().line_start(line).value;
    place_put_clipboard(source);
    const auto failure = stepped_vim(source);
    if (failure.has_value())
    {
        state_ = state_.with_vim(core::vim_interrupted(state_.vim()));
        return failure;
    }
    if (!state_.vim().pending.has_value())
    {
        return std::nullopt;
    }
    const core::TextBuffer &after = state_.vim_text();
    const bool outside = line.value > after.line_count() ||
                         bytes > after.line_end(line).value - after.line_start(line).value;
    const core::Offset origin{outside ? 0 : after.line_start(line).value + bytes};
    // 字の途中の起点の後ろに並ぶ継続バイト（境目なら 0・行の中の字は改行の手前で完結する）。
    const std::size_t inside =
        outside ? 0
                : core::leading_continuations(
                      after.text_range(origin, core::Offset{origin.value + code_point_bytes}));
    if (outside || (inside != 0 && core::vim_pending_splits_characters(state_.vim())))
    {
        state_ = state_.with_vim(core::vim_operator_cleared(state_.vim()));
        return core::VimRepeatFailure::refused;
    }
    return stepped_vim(VimStepSource{
        core::VimCommandMotion{text, std::nullopt, core::Offset{origin.value + inside}}});
}

// 答えを写し、断られた（ran_ex_result が refused を返した・評価の失敗も命令の要求の断りも・
// `:tabnext 9` など・Vim の did_emsg の clearopbeep）ならオペレータを捨てて真（#1549）。
bool EditorController::refused_operator_command(
    std::string_view text, const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    if (!ran_ex_result(text, result).has_value())
    {
        return false;
    }
    // 断りは Vim の clearopbeep で、INSERT の `Ctrl-o` の印は残す（#1569 の M1）。
    state_ = state_.with_vim(core::vim_operator_cleared(state_.vim()));
    return true;
}

// 跳ばない命令の成功の後（#1549）。動かないキャレットまでの空の範囲で閉じる（`d` は何も消さず `c`
// は INSERT へ入る・実測）。窓が後で行う要求（`:tabclose` の閉じる・一覧から頼んだ操作）は要求を
// 出してオペレータを捨て、タブを替えて待ちが消えていれば何もしない。
std::optional<core::VimRepeatFailure>
EditorController::operator_closed_in_place(const std::string &text)
{
    if (window_request_pending() || !state_.vim().pending.has_value())
    {
        state_ = state_.with_vim(core::vim_operator_cleared(state_.vim()));
        return std::nullopt;
    }
    return stepped_vim(VimStepSource{core::VimCommandMotion{text, std::nullopt}});
}

// オペレータ待ちの `:` の行き先（jumped_line の 1 本）。
std::optional<core::ExLineRequest>
EditorController::landing_line(const core::ExResult &result) const
{
    return jumped_line(result);
}

std::optional<core::VimRepeatFailure> EditorController::submit(const core::CommandPalette &palette)
{
    submit_palette(palette);
    return std::nullopt;
}

namespace
{
// 検索の行の Enter の鍵。Ctrl-G / Ctrl-T が動かした起点だけを運ぶ（無ければキャレットから・ADR 0043
// の決定 3）。
[[nodiscard]] core::VimSearchPattern submitted_pattern(const core::SearchLine &line,
                                                       const std::optional<SearchPreview> &preview)
{
    core::VimSearchPattern pattern{std::string(line.text()), line.direction(), std::nullopt};
    if (preview.has_value() && preview.value().placing == core::VimMatchOrigin::placed)
    {
        pattern.from = preview.value().from;
    }
    return pattern;
}
} // namespace

// 検索の確定は engine の 1 つの鍵（ADR 0032 の決定 3）。先に入力行を閉じてから送る。
// 通常モードの「検索: 」は語を逃がした鍵で入力行を開いたまま、「行: 」は `:N` と
// 同じ着地（ADR 0174 の決定 3・8）。
std::optional<core::VimRepeatFailure> EditorController::submit(const core::SearchLine &line)
{
    switch (line.prompt())
    {
    case core::InputLinePrompt::find:
        switch (state_.find().phase)
        {
        case FindPhase::find:
            return hop_find(line.text(), core::VimSearchDirection::forward, true);
        case FindPhase::replace_with:
            return advance_to_replacement(line);
        }
        std::unreachable();
    case core::InputLinePrompt::replace_with:
        return replace_current(line);
    case core::InputLinePrompt::go_to_line:
        go_to_line(line);
        return std::nullopt;
    // 名前の変更の「新しい名前: 」（#2004・ADR 0194 の決定 7）。
    case core::InputLinePrompt::rename:
        submit_rename(line);
        return std::nullopt;
    // Emmet で包む省略記法（#2473・ADR 0201 の 2026-12-25 の追補）。
    case core::InputLinePrompt::wrap_abbreviation:
        submit_wrap_abbreviation(line);
        return std::nullopt;
    // エクスプローラーの面の `/` `?`（#2119 の段 1）とファイル操作の名前（#1014・ADR 0204）。
    case core::InputLinePrompt::explorer_forward:
    case core::InputLinePrompt::explorer_backward:
    case core::InputLinePrompt::explorer_new_file:
    case core::InputLinePrompt::explorer_new_folder:
    case core::InputLinePrompt::explorer_rename:
        submit_explorer_name(line);
        return std::nullopt;
    case core::InputLinePrompt::search_forward:
    case core::InputLinePrompt::search_backward:
    case core::InputLinePrompt::ex:
    case core::InputLinePrompt::palette:
    case core::InputLinePrompt::substitute_confirm:
    case core::InputLinePrompt::jump_character:
    case core::InputLinePrompt::explorer_trash_confirm:
        break;
    }
    return submit_vim_search(line);
}

// Vim の `/` `?` の確定。
std::optional<core::VimRepeatFailure>
EditorController::submit_vim_search(const core::SearchLine &line)
{
    // Vim も確定の前に入力前の画面へ戻してから本当の検索をする（ex_getln.c の
    // finish_incsearch_highlighting）。着いた先は engine の鍵のあとの follow_caret が見せる。
    const auto preview = state_.search_preview();
    const core::VimSearchPattern pattern = submitted_pattern(line, preview);
    close_command_input();
    if (preview.has_value())
    {
        restore_search_origin(preview.value().origin);
    }
    const auto failure = step_vim(core::VimKey{pattern});
    // 検索の失敗（E486 E35 未対応の構文）は engine が not_found で返し、入力行の確定なので鳴らす。
    // 同じ報せでも後の `n` は鍵なので鳴らさない。layout の契約の破れ（refused）は使う人の断りでは
    // ないので鳴らさない（ADR 0153 の決定 1・2）。
    const auto &message = state_.command_message();
    if (failure == core::VimRepeatFailure::not_found && message.has_value())
    {
        reject(message.value());
    }
    return failure;
}

void EditorController::accept(const SubmitCommand &intent)
{
    // `:s///c` の問いの Enter と Ctrl+Enter は答えではない（Vim は無視する）。ごみ箱の問いは
    // 取り消して送らない（#1014・y か n だけが答え・レビュー n-1）。
    if (substitute_question() != nullptr || declined_trash())
    {
        return;
    }
    // `Ctrl-R` の後の Enter は名前にならない鍵で、行を確定しない（#2192 の実測）。
    if (state_.command_register_wait())
    {
        static_cast<void>(register_key(core::VimKey{core::VimSpecialKey::enter}));
        return;
    }
    // Ctrl+Enter は「置換後: 」の全件だけ（ADR 0174 の決定 3・7）。
    if (intent.all)
    {
        if (!refused_overflow())
        {
            replace_all_matches();
        }
        return;
    }
    static_cast<void>(confirmed_command());
}

// 確定の意図（Enter）だけが入力を履歴に足す。Esc は取消で、再生の中の <Esc> の確定
// （submitted_command を直接呼ぶ）も足さない（#725・ADR 0022 決定 2 の追補）。足すかを決めるのは
// remember の 1 か所（Ex の行は打った鍵が届いたときだけ・#1528 のレビュー M1）。
std::optional<core::VimRepeatFailure> EditorController::confirmed_command()
{
    note_command_key();
    constexpr core::VimKey enter{core::VimSpecialKey::enter};
    record_command_keys(std::span<const core::VimKey>{&enter, 1U});
    recorded_line_.reset();
    // あふれた行は履歴にも足さない（呼び出して確定すると切れた行になる・#1568）。
    if (refused_overflow())
    {
        return core::VimRepeatFailure::refused;
    }
    const auto &open = state_.command_input();
    if (open.has_value())
    {
        const CommandInput input = open.value();
        std::visit([this](const auto &value) { this->remember(value); }, input);
    }
    return submitted_command();
}

// Vim の getcmdline は `:` の行を、行の鍵が 1 つでも打たれたとき（some_key_typed）だけ履歴に
// 足す。再生（`@a` `.`）・`map` の右辺・:normal! だけで確定した行は足さない（Vim 9.1 の実測・
// #1528 のレビュー M1・D:/NeNeNib/scripts/20261112/c10b/h.vim）。
void EditorController::remember(const core::CommandLine &line)
{
    if (!command_line_typed_)
    {
        return;
    }
    state_ = state_.with_ex_history(state_.ex_history().remembered(line.text()));
    // `":` も同じ条件で置く（Vim の getcmdline の new_last_cmdline は some_key_typed
    // のとき・失敗した 行でも置く・#2192 の実測）。
    state_ =
        state_.with_vim(core::vim_command_line_remembered(state_.vim(), std::string{line.text()}));
}

// 「検索: 」の語も検索の履歴の 1 本へ（入力行の履歴は共用・ADR 0174 の決定 3）。
// 「行: 」と「置換後: 」は足さない。検索の行は打った鍵が無くても足す（Vim の getcmdline の
// `histype == HIST_SEARCH`・再生・`map` の右辺・:normal! の `/` も履歴に入る実測・#1528）。
void EditorController::remember(const core::SearchLine &line)
{
    if (line.prompt() == core::InputLinePrompt::go_to_line ||
        line.prompt() == core::InputLinePrompt::replace_with ||
        line.prompt() == core::InputLinePrompt::rename ||
        line.prompt() == core::InputLinePrompt::wrap_abbreviation ||
        core::explorer_search_prompt(line.prompt()) || core::explorer_name_prompt(line.prompt()))
    {
        return;
    }
    state_ = state_.with_search_history(
        state_.search_history().remembered(line.text(), line.separator()));
}

void EditorController::remember(const core::CommandPalette & /*palette*/)
{
    // 面の確定は履歴に足さない（#725）。
}

void EditorController::remember(const SubstituteQuestion & /*question*/)
{
    // 問いの答えは履歴に足さない。
}

void EditorController::remember(const TrashQuestion & /*question*/)
{
    // ごみ箱の問いの答えは履歴に足さない（#1014）。
}

void EditorController::remember(const JumpCharacter & /*line*/)
{
    // 跳び先の文字は履歴に足さない。
}

std::optional<core::VimRepeatFailure> EditorController::submit(const SubstituteQuestion &)
{
    return std::nullopt;
}

// 文字を打たずに Enter を押した 1 文字の入力行は取消と同じ（閉じた行は意図の出口の
// settle_easymotion が engine の待ちごと捨てる）。
std::optional<core::VimRepeatFailure> EditorController::submit(const JumpCharacter &)
{
    close_command_input();
    return std::nullopt;
}

// ごみ箱の問いの Enter は答えではない（SubmitCommand が先に問いを取り消す・再生の確定だけがここへ
// 来る）。
std::optional<core::VimRepeatFailure> EditorController::submit(const TrashQuestion &)
{
    return std::nullopt;
}

const SubstituteQuestion *EditorController::substitute_question() const noexcept
{
    const auto &input = state_.command_input();
    return input.has_value() ? std::get_if<SubstituteQuestion>(&input.value()) : nullptr;
}

// 問いが開いていれば文字を 1 つずつ答えとして読み、真を返す（入力行へは差し込まない）。答えが問いを
// 終えたら残りの文字は捨てる（窓の 1 打鍵は 1 文字）。録画中に打った文字は録る（Vim は問いの答えも
// 打った鍵として録る）。
bool EditorController::answered_question(std::string_view utf8)
{
    if (substitute_question() == nullptr)
    {
        return false;
    }
    core::Offset at{0};
    while (at.value < utf8.size() && substitute_question() != nullptr)
    {
        const char32_t code = core::code_point_at(utf8, at);
        at = core::next_code_point(utf8, at);
        record_question_key(core::VimKey{core::VimCharacter{code}});
        const auto reply = substitute_reply_of(code);
        if (reply.has_value())
        {
            answer_question(reply.value());
        }
    }
    return true;
}

void EditorController::record_question_key(const core::VimKey &key)
{
    if (state_.mode() != core::EditMode::vim || !state_.vim().macro_recording.has_value() ||
        !keys_typed())
    {
        return;
    }
    auto vim = state_.vim();
    core::vim_macro_typed(vim, std::span<const core::VimKey>{&key, 1U});
    state_ = state_.with_vim(std::move(vim));
}

// 答えは engine の 1 歩（vim_substitute_answered）で、写しは鍵と同じ stepped_vim を通る。問いが
// 終わったら、INSERT の `Ctrl-o` から開いた `:s` の INSERT を始め直す（ADR 0182 の決定 8）。
void EditorController::answer_question(core::SubstituteReply reply)
{
    const SubstituteQuestion *question = substitute_question();
    if (question == nullptr)
    {
        return;
    }
    const core::SubstituteAnswer answer{question->confirmation, reply};
    static_cast<void>(stepped_vim(VimStepSource{answer}));
    if (substitute_question() == nullptr)
    {
        resume_vim_insert();
    }
}

// 意図の入口の 1 か所（apply）が、答えでない意図の前に呼ぶ。問いを `q` と同じに終え、置いた分は
// 1 つの undo の単位で残す。
void EditorController::end_question_before(const EditorIntent &intent)
{
    // ごみ箱の問い（#1014）も同じ意図の側で、答えでない操作の前に送らずに閉じる。
    end_trash_question_before(keeps_question(intent));
    if (substitute_question() == nullptr || keeps_question(intent))
    {
        return;
    }
    answer_question(core::SubstituteReply::quit);
}

// 確定の失敗（検索の当たりが無い等）は再生を打ち切るので理由を返す（ADR 0048 の決定 8）。
std::optional<core::VimRepeatFailure> EditorController::submitted_command()
{
    const auto &open = state_.command_input();
    if (!open.has_value())
    {
        return std::nullopt;
    }
    if (refused_overflow())
    {
        return core::VimRepeatFailure::refused;
    }
    // 入力行は state_ が持つので、写し先が状態を書き換える前に値ごと複製する。
    const CommandInput input = open.value();
    return std::visit([this](const auto &value) { return this->submit(value); }, input);
}

// あふれた入力の確定は丸ごと断る（ADR 0022 の追補 #1568）。切れた命令・pattern を実行しない。
// 取消と同じに入力行を閉じ（検索の preview の起点へ戻す・`/` の待ちを捨てる・INSERT の `Ctrl-o`
// を始め直す）、1 行知らせて鳴らす。本文・レジスタ・マーク・未保存の印には触れない。呼んだ道は
// refused を返して再生（`.`・マクロ・`map` の右辺・fixture）を打ち切る。入力が開いていない・
// あふれていなければ偽で何もしない。
bool EditorController::refused_overflow()
{
    const auto &open = state_.command_input();
    if (!open.has_value() || !overflows_command(open.value()))
    {
        return false;
    }
    cancel_command_input();
    reject(core::ex_failure_message(core::ExFailure::too_long));
    return true;
}

// 鳴らすかは呼んだ道で決め、文字列（E で始まるか）では決めない（ADR 0153 の決定 3）。Ex の命令の
// 要求の中から呼ぶと、その命令は断りとして再生を打ち切る（ran_ex_result・まとめ枝 #1563）。
void EditorController::reject(core::DisplayText message)
{
    state_ = state_.with_command_message(std::move(message));
    ports_.bell.ring();
    // 断りの数（ran_ex_result が、命令の要求が後で断ったことを Vim の did_emsg として読む・
    // #1549・まとめ枝 #1563）。
    ++refusals_;
}

// 評価の失敗と設定の保存の失敗は知らせて refused を返す（再生を打ち切る・ADR 0022 の追補 #1526）。
std::optional<core::VimRepeatFailure> EditorController::evaluate_command(std::string_view text)
{
    close_command_input();
    if (text.empty())
    {
        return std::nullopt;
    }
    return ran_ex_result(text, executed_ex(text));
}

// 実行する Ex の評価（evaluate_command とオペレータ待ちの `:` が共用）。`:h` を省いた guifont= が
// 字体の一覧を読む前で断られたら、補完と同じ読み口で一覧を 1 回だけ読んでから評価し直す（使う人が
// 確定した命令の道だけ・起動・開く・打鍵・プレビューの道では読まない・ADR 0150 の 2026-12-01 の
// 追補の決定 7・R19-2 の N2）。命令の形は読まず、Ex の評価の答えで決める。'restorewindow' の今の
// 値を読む形（`rsw!` `rsw?`）も同じく、答えの印を見て window.v1 を 1 回読み直してから評価し直す
// （ほかの窓が切り替えた後の値に従う・ADR 0199 の 2026-12-06 の追補）。
std::expected<core::ExResult, core::ExEvaluationFailure>
EditorController::executed_ex(std::string_view text)
{
    auto result = evaluated_ex(text);
    if (result && result.value().reads_restore_window)
    {
        static_cast<void>(reread_window_memory());
        result = evaluated_ex(text);
    }
    const auto *failure = result ? nullptr : std::get_if<core::ExFailure>(&result.error());
    if (failure == nullptr || *failure != core::ExFailure::invalid_font_family ||
        font_families_.has_value())
    {
        return result;
    }
    list_font_families();
    return evaluated_ex(text);
}

// Ex の評価の 1 本（Ex の行とオペレータ待ちの `:` が同じ窓の状態を渡す・#1525・#1549）。
std::expected<core::ExResult, core::ExEvaluationFailure>
EditorController::evaluated_ex(std::string_view text) const
{
    // 文書の値の問い（`:set ft?` `ff?` `fenc?` `display?`）は評価がここから答える（#2355）。
    const Document &document = state_.document();
    core::ExWindowState window = ex_window_state();
    window.document = core::ExDocumentValues{state_.language(), document.encoding,
                                             save_line_ending_of(document, state_.line_ending()),
                                             state_.display()};
    return core::evaluate_ex(text, state_.settings(), window, state_.themes());
}

core::ExWindowState EditorController::ex_window_state() const
{
    core::ExWindowState window{
        state_.appearance(),    state_.vim().highlight,   state_.vim().incsearch,
        state_.vim().wrapscan,  state_.settings().indent, given_fonts(),
        window_memory_.restore, state_.vim_whichwrap(),   state_.vim().joinspaces};
    window.local_indent = state_.document().indent_override;
    window.typing_sounds = typing_sound_material_;
    return window;
}

// 評価した Ex の答えを写す（evaluate_command とオペレータ待ちの `:` が共用する 1 本・#1549）。
// 断りは評価の失敗も、命令の要求が後で断った（reject を通った・`:tabnext 9` `:tabclose` の最後の
// タブ・`:w` の E32 など）のも refused の 1 本で返す（Vim の emsg が先読みを捨てて再生を打ち切り、
// オペレータ待ちでは clearopbeep する・ADR 0022 の追補 #1525 / #1549・まとめ枝 #1563）。
std::optional<core::VimRepeatFailure> EditorController::ran_ex_result(
    std::string_view text, const std::expected<core::ExResult, core::ExEvaluationFailure> &result)
{
    if (!result)
    {
        return refused_ex_line(core::ex_refused_range(text, result.error()),
                               core::ex_failure_message(result.error(), text));
    }
    // `:r {file}`（#2320）は読んでから engine の 1 歩。読めなければ知らせて再生を打ち切る。
    if (const auto &read = result.value().read; read.has_value())
    {
        return read_lines_from(read.value());
    }
    // `:s` の族と `:d` `:y` `:g`、範囲だけの行の跳びは engine の 1 歩（ADR 0168 の決定 1・段 3a・
    // #2048）。E486 などの失敗は再生を打ち切る。
    const auto edit = engine_source(result.value());
    if (edit.has_value())
    {
        place_put_clipboard(edit.value());
        const auto failure = stepped_vim(edit.value());
        if (!failure.has_value())
        {
            retabbed_width(result.value().lines);
        }
        return failure;
    }
    const std::size_t refusals = refusals_;
    const bool requested = window_request_pending();
    if (ran_ex_request(result.value()))
    {
        // 再生の中で窓の要求（閉じる・操作）を立てた命令は、要求を残したまま再生を打ち切る。要求は
        // 鍵の列の後で窓が行うので、後ろの鍵が閉じる前の文書を変えない（#1569 の M2・Vim の
        // `:tabclose` は E784 で打ち切る）。打った鍵は今までどおり後ろを捨てない。
        return request_cuts_replay(refusals, requested)
                   ? std::optional{core::VimRepeatFailure::refused}
                   : std::nullopt;
    }
    // Vim が窓を決め直す option は、設定を写す前に今のキャレットの決め直しを頼む（#1524）。幅の
    // ある窓では続く persist_settings の clamp_scroll が新しい設定でその場で解く。
    if (result.value().rechecks_window)
    {
        follow_window_setting();
    }
    if (!placed_ex_values(result.value()))
    {
        reject(ui_notice(core::UiMessage::settings_unsaved));
        return core::VimRepeatFailure::refused;
    }
    apply_unsaved_ex(result.value());
    return noted_ex_result(text, result.value());
}

// Ex の行の断りの 1 本（#2343）。Vim は命令を断る前に範囲を歩くので、`;` のカーソルと番地の検索は
// 残る（`:2;+1foo` は 2 行目で E492）。範囲を歩けなければその報せ（E486 E20）が先で、message は
// 出さない。
core::VimRepeatFailure
EditorController::refused_ex_line(const std::optional<core::ExRangeWalk> &walk,
                                  core::DisplayText message)
{
    if (walk.has_value() && stepped_vim(VimStepSource{walk.value()}).has_value())
    {
        // 歩けなかった報せは engine の 1 歩が置いた。入力行の確定の断りなので鳴らす（ADR 0153）。
        // 範囲の歩きは文字組みも表示領域も求めないので、鳴らさない契約の破れはここへ来ない。
        message = state_.command_message().value_or(std::move(message));
    }
    reject(std::move(message));
    return core::VimRepeatFailure::refused;
}

// 答えが置く文書の字下げの上書きと、保存する設定を置く。文書の上書きを先に置き、設定の保存に
// 失敗したら戻して偽（`:set ts=` は 2 つを 1 度に変える・#2463）。
bool EditorController::placed_ex_values(const core::ExResult &result)
{
    const core::IndentOverride before = state_.document().indent_override;
    const core::IndentOverride local = result.local_indent.value_or(before);
    state_ = state_.with_indent_override(local);
    const auto settings = saved_ex_settings(result);
    const auto sounded = core::typewriter_sound_of(state_.settings());
    if (settings.has_value() && !persist_settings(settings.value()))
    {
        state_ = state_.with_indent_override(before);
        return false;
    }
    introduce_typing_sound(sounded);
    if (!(local == before))
    {
        follow_after_settings(false);
    }
    return true;
}

// `:retab N` が本文を作り直した後に、今の文書の Tab の幅を N にする（Vim の ex_retab が置くのも
// バッファの値だけ・#2463）。窓の決め直しは `:set ts=` と同じ。
void EditorController::retabbed_width(const std::optional<core::ExLinesRequest> &lines)
{
    if (!lines.has_value() || !lines.value().tab_stop.has_value())
    {
        return;
    }
    core::IndentOverride local = state_.document().indent_override;
    local.tab_stop = lines.value().tab_stop;
    follow_window_setting();
    state_ = state_.with_indent_override(local);
    follow_after_settings(false);
}

// Ex の答えが保存する設定（無ければ値なし）。写しは core の ex_settings_of の 1 本で、`.nibrc` の
// 重ねと同じ関数を通る（ADR 0206 の決定 5・#2326）。
std::optional<core::EditorSettings>
EditorController::saved_ex_settings(const core::ExResult &result) const
{
    return core::ex_settings_of(result, state_.settings());
}

// 写した答えの知らせ。複数の引数の `:set` が途中で止まった（#1561）なら、前の引数の分は写したまま、
// Vim の do_set の emsg と同じく知らせて断る（再生を打ち切る）。
std::optional<core::VimRepeatFailure>
EditorController::noted_ex_result(std::string_view text, const core::ExResult &result)
{
    // 音の入っていないビルドで音をオンにしたら、値は置いてその旨を知らせる（ADR 0211）。
    const bool absent =
        result.asks_typing_sound && typing_sound_material_ == core::TypingSoundMaterial::absent;
    state_ = state_.with_command_message(
        absent ? std::optional{ui_notice(core::UiMessage::notice_typing_sound_absent)}
               : result.message);
    if (result.stopped.has_value())
    {
        reject(core::ex_failure_message(result.stopped.value(), text));
        return core::VimRepeatFailure::refused;
    }
    return std::nullopt;
}

// Ex の答えのうち命令の要求（タブ・行番号・窓・面・文書・ルート・言語・構文・クリップボード）を
// 1 つ実行したら真。ルート（`:set root=.`）だけは解いた値を設定へ書き、ほかは設定を保存しない。
// 知らせは写し先が決める。
bool EditorController::ran_ex_request(const core::ExResult &result)
{
    if (result.tab.has_value())
    {
        run_tab_request(result.tab.value());
        return true;
    }
    // 範囲だけの行（`:'<,'>` だけの行も）は ran_ex_result が先に engine へ流すので、ここへ来ない。
    if (result.window.has_value())
    {
        run_window_command(result.window.value(), result.window_path);
        return true;
    }
    if (result.resize.has_value())
    {
        resize_pane(result.resize.value());
        return true;
    }
    if (result.palette.has_value())
    {
        run_palette_request(result.palette.value());
        return true;
    }
    // `:delmarks`（#1932・ADR 0197 の決定 5）。
    if (result.delmarks.has_value())
    {
        run_delmarks_request(result.delmarks.value());
        return true;
    }
    // 状態を見るだけの命令（#2193 の段 2）。
    if (result.view.has_value())
    {
        run_view_request(result.view.value());
        return true;
    }
    if (result.document.has_value())
    {
        run_document_request(result.document.value());
        return true;
    }
    // `:set root=.` は文書のフォルダを解いて設定へ書く（ADR 0162 の決定 7）。
    if (result.root.has_value())
    {
        run_root_request(result.root.value());
        return true;
    }
    if (result.map.has_value())
    {
        run_map_request(result.map.value());
        return true;
    }
    // `:hardcopy` は F1 の一覧の「印刷」と同じ意図へ渡す（ADR 0177 の決定 1）。
    if (result.print.has_value())
    {
        run_print_request(result.print.value());
        return true;
    }
    return answer_current_value(result);
}

// Ex の答えのうち保存しない値（表示形式・検索の強調・incsearch）を写す。
void EditorController::apply_unsaved_ex(const core::ExResult &result)
{
    // 表示形式は文書の値で、窓の問いの「はい」と同じ 1 本を通る（ADR 0140 の決定 3）。
    const auto &display = result.display;
    if (display.has_value())
    {
        accept(SelectDisplay{display.value()});
    }
    // 検索の当たりの強調は設定ではなく Vim の状態なので、保存せずここで写す（ADR 0037 の決定 2）。
    const auto &highlight = result.highlight;
    if (highlight.has_value())
    {
        core::VimState vim = state_.vim();
        vim.highlight = core::requested_highlight(vim.highlight, highlight.value());
        state_ = state_.with_vim(std::move(vim));
    }
    // incsearch も同じく Vim の状態で、保存しない（ADR 0041 の決定 6）。
    const auto &incsearch = result.incsearch;
    if (incsearch.has_value())
    {
        core::VimState vim = state_.vim();
        vim.incsearch = incsearch.value();
        state_ = state_.with_vim(std::move(vim));
    }
    // 'wrapscan' も Vim の状態で、保存しない（#1561）。
    const auto &wrapscan = result.wrapscan;
    if (wrapscan.has_value())
    {
        core::VimState vim = state_.vim();
        vim.wrapscan = wrapscan.value();
        state_ = state_.with_vim(std::move(vim));
    }
    // 'joinspaces' も Vim の状態で、保存しない（#2367・D178）。
    const auto &joinspaces = result.joinspaces;
    if (joinspaces.has_value())
    {
        core::VimState vim = state_.vim();
        vim.joinspaces = joinspaces.value();
        state_ = state_.with_vim(std::move(vim));
    }
    // 窓の位置と大きさを覚えるか（ADR 0199 の決定 10）。設定に載せず window.v1 へその場で書く。
    const auto &restore_window = result.restore_window;
    if (restore_window.has_value())
    {
        set_restore_window(restore_window.value());
    }
}

void EditorController::run_palette_request(const core::ExPaletteRequest &request)
{
    // `:marks {字}` の当たりが無ければ E283 で断って開かない（#1932・ADR 0197 の決定 1）。
    if (!marks_requested(request))
    {
        return;
    }
    const bool active = request.scope == core::PaletteScope::tabs && request.query.empty();
    open_palette(core::palette_input_for(core::PaletteQuery{request.scope, request.query}),
                 active ? state_.active_tab() : 0);
    // `:e {無い名前}` は、候補の後ろにその名前の「新しいファイル」の行を足す（D197・#2538）。
    if (request.scope != core::PaletteScope::files)
    {
        return;
    }
    if (const auto fresh = new_file_choice(request.query); fresh.has_value())
    {
        extend_palette({fresh.value()});
    }
}

// `map` の要求は設定の行を書き換えて v4 へ保存し、表は persist_settings が作り直す（ADR 0176 の
// 決定 6）。成功は Vim と同じく何も出さない。引数なしの一覧（Ctrl+P の読むだけの出どころ）は
// まだ無い（出どころの記号が決まっていない）ので断る。
void EditorController::run_map_request(const core::ExMapRequest &request)
{
    switch (request.verb)
    {
    case core::ExMapVerb::list:
        reject(ui_notice(core::UiMessage::notice_map_list_unsupported));
        return;
    case core::ExMapVerb::add:
    case core::ExMapVerb::remove:
    case core::ExMapVerb::leader:
        break;
    }
    const auto settings = core::map_edited(state_.settings(), request);
    if (!settings)
    {
        reject(core::ex_map_failure_message(settings.error()));
        return;
    }
    if (request.verb == core::ExMapVerb::remove && refused_nibrc_unmap(request))
    {
        return;
    }
    if (!persist_settings(settings.value()))
    {
        reject(ui_notice(core::UiMessage::settings_unsaved));
    }
}

// `:set language=<名前>` `:set language?` `:set language&`（ADR 0123 の追補 2026-11-13 の決定 2・
// 8）。選んだ値は設定 v4 の ui_language へ既存の保存の入口で書き、解決し直して状態に置く（frame
// の文はその場で変わる）。OS を観測するのは system を選んだときだけ（決定案 6）。保存できなければ
// 断って言語を変えない（`:set lsp` と同じ）。問い（`?`）は読むだけで保存を通さない。どの形も今の
// 希望値を 1 行で知らせ、希望値と解決済みの値が違う名前なら括弧で添える（`language=system (ja)`・
// `language=ko (en)`）。
void EditorController::answer_display_language(const core::ExDisplayLanguageRequest &request)
{
    auto settings = state_.settings();
    if (request.chosen.has_value())
    {
        settings.ui_language = request.chosen.value();
        if (!persist_settings(settings))
        {
            reject(ui_notice(core::UiMessage::settings_unsaved));
            return;
        }
        resolve_display_language();
    }
    std::string shown = "language=";
    shown += core::display_language_choice_name(settings.ui_language);
    if (core::display_language_choice_name(settings.ui_language) !=
        core::display_language_code(state_.display_language()))
    {
        shown += " (";
        shown += core::display_language_code(state_.display_language());
        shown += ")";
    }
    state_ = state_.with_command_message(core::DisplayText::parse(shown).value());
}

// 「行: 」の数は鍵の `{N}G` と同じ engine の着地を `:N` と同じ写しの道で写す（2 本にしない）。
// 番地 1 つの数は必ず本文の中へ寄るので、断りの知らせも警告音も無い（Vim も `:8000` は黙って
// 最後の行へ）。
void EditorController::jump_to_line(const core::ExLineRequest &request)
{
    static_cast<void>(stepped_vim(VimStepSource{request}));
}

// タブとバッファの Ex の写し先（決定 4〜6・#2191）。行き先は gt / gT と同じ tab_destination の
// 1 本（switch_tab_by）。`:tabclose` は状態を変えず、閉じたいタブの位置だけを載せる（決定 6）。
void EditorController::run_tab_request(const core::ExTabRequest &request)
{
    switch (request.verb)
    {
    case core::ExTabVerb::next:
    case core::ExTabVerb::previous:
    case core::ExTabVerb::first:
    case core::ExTabVerb::last:
        switch_tab_by(request);
        return;
    case core::ExTabVerb::open:
        open_ex_tab(request.path);
        return;
    case core::ExTabVerb::close:
        state_ = state_.with_close_request(state_.active_tab());
        return;
    case core::ExTabVerb::list:
        accept(OpenTabList{});
        return;
    case core::ExTabVerb::only:
        close_other_tabs(request.forced);
        return;
    case core::ExTabVerb::move:
        move_active_tab(request);
        return;
    case core::ExTabVerb::delete_buffer:
        delete_active_buffer(request.forced);
        return;
    }
    std::unreachable();
}

// 読んだ字体の一覧（まだ読んでいなければ空の列）。
core::FontFamilies EditorController::given_fonts() const
{
    return font_families_.value_or(core::FontFamilies::none());
}

// 入力行が字体の補完を求めたら、字体の一覧をプロセスで 1 回だけ読んで入力行へ入れる（#597・D58）。
// 一覧は変わらないものとして再読しない。読めなければ空の列のまま（候補は打った値だけ・知らせなし）。
void EditorController::reach_font_families()
{
    const auto &input = state_.command_input();
    if (font_families_.has_value() || !input.has_value() || !wants_font_families(input.value()))
    {
        return;
    }
    list_font_families();
    state_ = state_.with_command_input(with_font_families(input.value(), given_fonts()));
}

// 字体の一覧を読む 1 本（補完と、`:h` を省いた guifont= の確定・#597・N2）。読めなければ空の列。
void EditorController::list_font_families()
{
    auto listed = ports_.fonts.list();
    font_families_ = listed.has_value() ? core::FontFamilies::from(std::move(listed).value())
                                        : core::FontFamilies::none();
}

// ------------------------------------------------------- 通常モードの検索と行へ移動（ADR 0174）

void EditorController::accept(const BeginFind &)
{
    switch (state_.mode())
    {
    case core::EditMode::vim:
        static_cast<void>(step_vim_command(core::VimKey{core::VimCharacter{U'/'}}));
        return;
    case core::EditMode::ordinary:
        break;
    }
    open_find(FindPhase::find);
}

void EditorController::open_find(FindPhase phase)
{
    FindState find = state_.find();
    find.phase = phase;
    state_ = state_.with_find(std::move(find));
    // Vim の `/` と同じく、開いたときのスクロールとキャレットを preview の戻り先と起点にする
    // （ADR 0041 の決定 3）。前回の語を置くので、開いた時点で当たりを見せる。
    const ScrollState origin = settled_scroll();
    state_ = state_.with_command_input(core::SearchLine::opened_find(state_.find().pattern));
    state_ = state_.with_search_preview(
        SearchPreview{std::nullopt, origin, state_.text().position_of(state_.selection().caret)});
    update_search_preview();
}

void EditorController::accept(const BeginGoToLine &)
{
    switch (state_.mode())
    {
    case core::EditMode::vim:
        static_cast<void>(step_vim_command(core::VimKey{core::VimCharacter{U':'}}));
        return;
    case core::EditMode::ordinary:
        break;
    }
    state_ = state_.with_command_input(core::SearchLine::opened_go_to_line());
}

// Vim モードは `:` の入力行に `%s/` を前置きする（決定 2・確定は ADR 0168 の `:s`）。通常モードは
// 置換の流れの「検索: 」（決定 3）。
void EditorController::accept(const BeginReplace &)
{
    switch (state_.mode())
    {
    case core::EditMode::vim:
        static_cast<void>(step_vim_command(core::VimKey{core::VimCharacter{U':'}}));
        accept(CommandText{std::string(vim_replace_prefix)});
        return;
    case core::EditMode::ordinary:
        break;
    }
    open_find(FindPhase::replace_with);
}

// 「今の当たり」（キャレットを含むか次の当たり・決定
// 7）へ移る。起点をその当たりの直前の文字に置いて hop_find
// で探すので、キャレットの始まりにある当たりも飛ばさず、最後の検索と塗りは「検索: 」の Enter
// と同じになる。当たりが本文の先頭なら起点を置けないので、探した後にキャレットを戻す。
std::optional<core::VimRepeatFailure>
EditorController::advance_to_replacement(const core::SearchLine &line)
{
    if (line.text().empty())
    {
        return std::nullopt;
    }
    FindState find = state_.find();
    find.pattern = std::string(line.text());
    state_ = state_.with_find(std::move(find));
    const auto pattern = find_pattern();
    const auto match = pattern.has_value() ? current_find_match(state_.text(), pattern.value(),
                                                                state_.selection().caret)
                                           : std::nullopt;
    if (match.has_value())
    {
        restart_find_before(match.value().begin);
    }
    const auto failure = hop_find(line.text(), core::VimSearchDirection::forward, true);
    if (failure.has_value())
    {
        return failure;
    }
    if (match.has_value() && state_.selection().caret != match.value().begin)
    {
        move_caret_to(match.value().begin, core::SelectionAnchoring::collapse);
    }
    state_ =
        state_.with_command_input(core::SearchLine::opened_replace_with(state_.find().replacement));
    return std::nullopt;
}

std::optional<core::VimPattern> EditorController::find_pattern() const
{
    const std::string &typed = state_.find().pattern;
    if (typed.empty())
    {
        return std::nullopt;
    }
    auto parsed = core::VimPattern::parse(
        core::literal_pattern(typed, core::VimSearchDirection::forward),
        core::VimSearchDirection::forward, core::search_case(state_.settings()));
    if (!parsed)
    {
        return std::nullopt;
    }
    return std::move(parsed).value();
}

// 今の当たり（キャレットを含むか次の当たり・current_find_match の 1 本）を置き換える Edit 1 回
// （undo 1 単位・restore はそのときのキャレット）。当たりが無ければ「検索: 」の Enter と同じ E486。
// 置き換えた後は次の当たりへ移る（最後の 1 件の後の E486 は確定の断りではないので鳴らさない）。
std::optional<core::VimRepeatFailure>
EditorController::replace_current(const core::SearchLine &line)
{
    FindState find = state_.find();
    find.replacement = std::string(line.text());
    state_ = state_.with_find(find);
    const auto pattern = find_pattern();
    if (!pattern.has_value())
    {
        return std::nullopt;
    }
    const auto match = current_find_match(state_.text(), pattern.value(), state_.selection().caret);
    if (!match.has_value())
    {
        return hop_find(find.pattern, core::VimSearchDirection::forward, true);
    }
    replace(match.value(), find.replacement, core::EditBoundary::separate);
    restart_find_before(state_.selection().caret);
    return hop_find(find.pattern, core::VimSearchDirection::forward, false);
}

void EditorController::replace_all_matches()
{
    const auto &input = state_.command_input();
    const auto *line = input.has_value() ? std::get_if<core::SearchLine>(&input.value()) : nullptr;
    if (line == nullptr || line->prompt() != core::InputLinePrompt::replace_with)
    {
        return;
    }
    FindState find = state_.find();
    find.replacement = std::string(line->text());
    state_ = state_.with_find(find);
    const auto pattern = find_pattern();
    if (!pattern.has_value())
    {
        return;
    }
    const auto edit = core::substituted_all(state_.text(), pattern.value(), find.replacement,
                                            core::maximum_document_bytes);
    if (!edit.has_value())
    {
        // 写し先が足りなければここでコンパイルが落ちる（CPP-002）。
        switch (edit.error())
        {
        case core::SubstituteFailure::no_match:
            static_cast<void>(hop_find(find.pattern, core::VimSearchDirection::forward, true));
            return;
        // 通常モードの語は literal で群を持たないので too_complex にはならない。来たら同じく断る。
        case core::SubstituteFailure::too_large:
        case core::SubstituteFailure::too_complex:
            // 全件の置換の後の文書が開ける上限を超えるときの知らせ（#1376・印刷の上限と同じ流儀・
            // 上限は定数から差し込む）。入力行の確定の断りなので鳴らす（ADR 0153 の決定 1）。
            reject(ui_notice(core::UiMessage::notice_replace_too_large,
                             {core::binary_size_text(core::maximum_document_bytes)}));
            return;
        }
        return;
    }
    const core::Offset end{edit.value().at.value + edit.value().removed.size()};
    replace(core::OffsetRange{edit.value().at, end}, edit.value().inserted,
            core::EditBoundary::separate);
    restart_find_before(state_.selection().caret);
}

// 起点（preview の from）は「その次の文字から探す」位置なので、at の直前の文字に置く。
// at が本文の先頭なら先頭（先頭の当たりは折り返して最後に着く・限界）。
void EditorController::restart_find_before(core::Offset at)
{
    core::Offset before = at;
    if (at.value > 0)
    {
        const std::size_t window = std::min<std::size_t>(at.value, code_point_bytes);
        const core::Offset begin{at.value - window};
        const std::string tail = state_.text().text_range(begin, at);
        before = core::Offset{begin.value +
                              core::previous_code_point(tail, core::Offset{tail.size()}).value};
    }
    state_ = state_.with_search_preview(
        SearchPreview{std::nullopt, settled_scroll(), state_.text().position_of(before)});
}

std::optional<core::VimRepeatFailure> EditorController::step_vim_command(core::VimKey key)
{
    if (state_.mode() == core::EditMode::vim && state_.vim().mode == core::VimMode::insert)
    {
        static_cast<void>(step_vim(core::VimKey{core::VimSpecialKey::escape}));
    }
    return step_vim(key);
}

// 語は Vim の最後の検索と同じ値（逃がした形）として engine の鍵 1 つで探す（決定 4・5・6）。起点は
// preview の起点（開いたときか前の当たりのキャレット）で、着いた後は入力行を開いたまま、今の画面と
// キャレットを次の起点にする。空の語は何もしない。
std::optional<core::VimRepeatFailure>
EditorController::hop_find(std::string_view word, core::VimSearchDirection relative, bool confirmed)
{
    const std::string typed(word);
    if (typed.empty())
    {
        return std::nullopt;
    }
    FindState find = state_.find();
    find.pattern = typed;
    state_ = state_.with_find(std::move(find));
    const auto preview = state_.search_preview();
    const std::optional<core::TextPosition> from =
        preview.has_value() ? std::optional{preview.value().from} : std::nullopt;
    if (preview.has_value())
    {
        restore_search_origin(preview.value().origin);
    }
    const auto failure = step_vim(core::VimKey{
        core::VimSearchPattern{core::literal_pattern(typed, relative), relative, from}});
    // 鳴らすのは Enter の断りだけ（F3 は鍵・ADR 0153 の決定 1・2）。
    const auto &message = state_.command_message();
    if (confirmed && failure == core::VimRepeatFailure::not_found && message.has_value())
    {
        reject(message.value());
    }
    state_ = state_.with_search_preview(SearchPreview{
        std::nullopt, settled_scroll(), state_.text().position_of(state_.selection().caret)});
    return failure;
}

void EditorController::repeat_find(core::VimSearchDirection relative)
{
    const auto &last = state_.vim().last_search;
    const bool along = !last.has_value() || last.value().direction() == relative;
    static_cast<void>(step_vim_command(core::VimKey{core::VimCharacter{along ? U'n' : U'N'}}));
}

void EditorController::go_to_line(const core::SearchLine &line)
{
    const std::string typed(line.text());
    close_command_input();
    if (typed.empty())
    {
        return;
    }
    const auto target = core::go_to_line_target(typed);
    if (!target.has_value())
    {
        // 「行: 」が数でないときの知らせ（ADR 0174 の決定 8）。
        reject(ui_notice(core::UiMessage::notice_go_to_line_invalid));
        return;
    }
    jump_to_line(core::ExLineRequest{core::ExRange{
        {core::ExAddress{core::ExAddressBase::number, target.value().line, '\0', 0, false}}}});
    const auto column = target.value().column;
    if (!column.has_value())
    {
        return;
    }
    const core::LineNumber landed = state_.text().position_of(state_.selection().caret).line;
    accept(PlaceCaret{
        core::TextPosition{landed, core::Column{std::max<std::size_t>(column.value(), 1)}},
        core::SelectionAnchoring::collapse});
}

void EditorController::close_command_input()
{
    // 入力行の変換は入力行と一緒に消える（ADR 0061 の決定 3・#635 の追記）。
    const bool opened = command_line_active();
    state_ = state_.with_command_input(std::nullopt);
    command_line_typed_ = false;
    if (opened)
    {
        state_ = state_.with_composition(std::nullopt);
    }
}
} // namespace nenenib::application
