#include "CommandInput.hpp"

#include "CommandChoice.hpp"
#include "CommandChoiceKind.hpp"
#include "FontFamilies.hpp"
#include "FontValueCandidates.hpp"
#include "PaletteScope.hpp"

#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace nenenib::application
{
namespace
{
// プロンプトの文字はこの表だけが決める。写し先が足りなければコンパイルが落ちる（CPP-002）。
// 検索の行は `/` `?` と通常モードの「検索: 」「行: 」（ADR 0174 の決定 3）。
// 行が持つプロンプトの 1 つ。
[[nodiscard]] core::InputLinePrompt prompt_of(const core::SearchLine &line)
{
    return line.prompt();
}

[[nodiscard]] core::InputLinePrompt prompt_of(const core::CommandLine &)
{
    return core::InputLinePrompt::ex;
}

[[nodiscard]] core::InputLinePrompt prompt_of(const core::CommandPalette &)
{
    return core::InputLinePrompt::palette;
}

[[nodiscard]] core::InputLinePrompt prompt_of(const SubstituteQuestion &)
{
    return core::InputLinePrompt::substitute_confirm;
}

[[nodiscard]] core::InputLinePrompt prompt_of(const JumpCharacter &)
{
    return core::InputLinePrompt::jump_character;
}

[[nodiscard]] core::InputLinePrompt prompt_of(const TrashQuestion &)
{
    return core::InputLinePrompt::explorer_trash_confirm;
}

// ごみ箱の問い（#1014）。文は開いたときに画面の言語で組んだもの。キャレットは文の終わり。
[[nodiscard]] core::InputLineView view_of(const TrashQuestion &question)
{
    const core::Offset caret{question.shown.size()};
    return core::InputLineView{prompt_of(question), question.shown, caret, {}, std::nullopt};
}

// 1 文字の入力行は打った文字を持たない（確定した文字はすぐ engine へ流す）。見えるのはプロンプト
// だけで、キャレットは空の行の頭（IME の変換は入力行の差し込みとして描く）。
[[nodiscard]] core::InputLineView view_of(const JumpCharacter &line)
{
    return core::InputLineView{prompt_of(line), std::string{}, core::Offset{0}, {}, std::nullopt};
}

// `:s///c` の問いの文（Vim の do_sub の文言・英語のまま訳さない・ADR 0168 の決定 6）。Vim の文の
// `^E/^Y` は段 2a で受けないので出さない。キャレットは文の終わり（Vim は問いの後ろで待つ）。
[[nodiscard]] core::InputLineView view_of(const SubstituteQuestion &question)
{
    std::string text = "replace with " + question.confirmation.shown + " (y/n/a/q/l)?";
    const core::Offset caret{text.size()};
    return core::InputLineView{prompt_of(question), std::move(text), caret, {}, std::nullopt};
}

// 検索は補完も候補も持たないので、見え方の列は空になる（ADR 0032 の決定 1）。
[[nodiscard]] core::InputLineView view_of(const core::SearchLine &line)
{
    return core::InputLineView{
        prompt_of(line), std::string(line.text()), line.caret(), {}, std::nullopt};
}

// 補完を持つ入力行の見え方。写し先が足りなければコンパイルが落ちる（CPP-002）。
[[nodiscard]] core::InputLineView view_of(const core::CommandLine &line)
{
    return core::InputLineView{
        prompt_of(line),    std::string(line.text()), line.caret(),
        line.completions(), line.completion_index(),  line.completion_first()};
}

// Ex の補完を持つのは `:` の出どころだけ。ほかの出どころの入力は候補の絞り込み（ADR 0060 の
// 決定 5）。
[[nodiscard]] std::vector<std::string> completions_of(const core::CommandPalette &palette)
{
    switch (palette.scope())
    {
    case core::PaletteScope::commands:
        return palette.input().completions();
    case core::PaletteScope::files:
    case core::PaletteScope::tabs:
    case core::PaletteScope::bookmarks:
    case core::PaletteScope::history:
    case core::PaletteScope::folder:
    case core::PaletteScope::operations:
    case core::PaletteScope::project_hits:
    case core::PaletteScope::diagnostics:
    case core::PaletteScope::references:
    case core::PaletteScope::symbols:
    case core::PaletteScope::code_actions:
    case core::PaletteScope::marks:
    case core::PaletteScope::registers:
    case core::PaletteScope::jumps:
    case core::PaletteScope::changes:
    case core::PaletteScope::messages:
        return {};
    }
    std::unreachable();
}

[[nodiscard]] bool wants_fonts(const core::CommandLine &line)
{
    return core::completes_font_family(line.text());
}

[[nodiscard]] bool wants_fonts(const core::CommandPalette &palette)
{
    return core::completes_font_family(palette.input().text());
}

[[nodiscard]] bool wants_fonts(const core::SearchLine & /*line*/)
{
    return false;
}

[[nodiscard]] bool wants_fonts(const SubstituteQuestion & /*question*/)
{
    return false;
}

[[nodiscard]] bool wants_fonts(const JumpCharacter & /*line*/)
{
    return false;
}

[[nodiscard]] bool wants_fonts(const TrashQuestion & /*question*/)
{
    return false;
}

[[nodiscard]] CommandInput fonts_given(const core::CommandLine &line,
                                       const core::FontFamilies &fonts)
{
    return line.with_fonts(fonts);
}

[[nodiscard]] CommandInput fonts_given(const core::CommandPalette &palette,
                                       const core::FontFamilies &fonts)
{
    return palette.with_fonts(fonts);
}

[[nodiscard]] CommandInput fonts_given(const core::SearchLine &line,
                                       const core::FontFamilies & /*fonts*/)
{
    return line;
}

[[nodiscard]] CommandInput fonts_given(const SubstituteQuestion &question,
                                       const core::FontFamilies & /*fonts*/)
{
    return question;
}

[[nodiscard]] CommandInput fonts_given(const JumpCharacter &line,
                                       const core::FontFamilies & /*fonts*/)
{
    return line;
}

[[nodiscard]] CommandInput fonts_given(const TrashQuestion &question,
                                       const core::FontFamilies & /*fonts*/)
{
    return question;
}

[[nodiscard]] core::InputLineView view_of(const core::CommandPalette &palette)
{
    const core::CommandLine &line = palette.input();
    return core::InputLineView{
        prompt_of(palette),      std::string(line.text()), line.caret(),
        completions_of(palette), line.completion_index(),  line.completion_first()};
}

// 履歴の上下の写し。写し先が足りなければコンパイルが落ちる（CPP-002）。
[[nodiscard]] CommandInput recalled_of(const core::CommandLine &line, const core::InputHistory &ex,
                                       const core::InputHistory & /*search*/,
                                       core::CommandEdit direction)
{
    return line.recalled(ex, direction);
}

[[nodiscard]] CommandInput recalled_of(const core::SearchLine &line,
                                       const core::InputHistory & /*ex*/,
                                       const core::InputHistory &search,
                                       core::CommandEdit direction)
{
    // 「行: 」と「置換後: 」と「新しい名前: 」は検索ではないので検索の履歴を歩かない（ADR 0174 の
    // 決定 3・8・#2004）。面の `/` `?` も本文の検索の履歴を歩かない（#2119）。
    if (line.prompt() == core::InputLinePrompt::go_to_line ||
        line.prompt() == core::InputLinePrompt::replace_with ||
        line.prompt() == core::InputLinePrompt::rename ||
        line.prompt() == core::InputLinePrompt::wrap_abbreviation ||
        core::explorer_search_prompt(line.prompt()) || core::explorer_name_prompt(line.prompt()))
    {
        return line;
    }
    return line.recalled(search, direction);
}

[[nodiscard]] CommandInput recalled_of(const core::CommandPalette &palette,
                                       const core::InputHistory & /*ex*/,
                                       const core::InputHistory & /*search*/,
                                       core::CommandEdit /*direction*/)
{
    return palette;
}

[[nodiscard]] CommandInput recalled_of(const SubstituteQuestion &question,
                                       const core::InputHistory & /*ex*/,
                                       const core::InputHistory & /*search*/,
                                       core::CommandEdit /*direction*/)
{
    return question;
}

[[nodiscard]] CommandInput recalled_of(const JumpCharacter &line, const core::InputHistory & /*ex*/,
                                       const core::InputHistory & /*search*/,
                                       core::CommandEdit /*direction*/)
{
    return line;
}

[[nodiscard]] CommandInput recalled_of(const TrashQuestion &question,
                                       const core::InputHistory & /*ex*/,
                                       const core::InputHistory & /*search*/,
                                       core::CommandEdit /*direction*/)
{
    return question;
}

[[nodiscard]] bool recalls_of(const core::CommandLine &line, const core::InputHistory &ex,
                              const core::InputHistory & /*search*/, core::CommandEdit direction)
{
    return line.recalls(ex, direction);
}

[[nodiscard]] bool recalls_of(const core::SearchLine &line, const core::InputHistory & /*ex*/,
                              const core::InputHistory &search, core::CommandEdit direction)
{
    return line.prompt() == core::InputLinePrompt::go_to_line ||
           line.prompt() == core::InputLinePrompt::replace_with ||
           line.prompt() == core::InputLinePrompt::rename ||
           line.prompt() == core::InputLinePrompt::wrap_abbreviation ||
           core::explorer_search_prompt(line.prompt()) ||
           core::explorer_name_prompt(line.prompt()) || line.recalls(search, direction);
}

[[nodiscard]] bool recalls_of(const core::CommandPalette & /*palette*/,
                              const core::InputHistory & /*ex*/,
                              const core::InputHistory & /*search*/,
                              core::CommandEdit /*direction*/)
{
    return true;
}

// 問いは履歴を歩かない（上下は無視する答えで、失敗にしない）。
[[nodiscard]] bool recalls_of(const SubstituteQuestion & /*question*/,
                              const core::InputHistory & /*ex*/,
                              const core::InputHistory & /*search*/,
                              core::CommandEdit /*direction*/)
{
    return true;
}

[[nodiscard]] bool recalls_of(const JumpCharacter & /*line*/, const core::InputHistory & /*ex*/,
                              const core::InputHistory & /*search*/,
                              core::CommandEdit /*direction*/)
{
    return true;
}

[[nodiscard]] bool recalls_of(const TrashQuestion & /*question*/, const core::InputHistory & /*ex*/,
                              const core::InputHistory & /*search*/,
                              core::CommandEdit /*direction*/)
{
    return true;
}

[[nodiscard]] bool overflows_of(const core::CommandLine &line)
{
    return line.overflowed();
}

[[nodiscard]] bool overflows_of(const core::SearchLine &line)
{
    return line.overflowed();
}

[[nodiscard]] bool overflows_of(const core::CommandPalette &palette)
{
    return palette.input().overflowed();
}

[[nodiscard]] bool overflows_of(const SubstituteQuestion & /*question*/)
{
    return false;
}

[[nodiscard]] bool overflows_of(const JumpCharacter & /*line*/)
{
    return false;
}

[[nodiscard]] bool overflows_of(const TrashQuestion & /*question*/)
{
    return false;
}

// 文字の差し込みと行の編集（問いは文字を答えとして controller が先に読むので、ここでは変えない）。
template <typename Input> [[nodiscard]] auto inserted_of(const Input &input, std::string_view text)
{
    return input.inserted(text);
}

[[nodiscard]] std::expected<SubstituteQuestion, core::ExFailure>
inserted_of(const SubstituteQuestion &question, std::string_view /*text*/)
{
    return question;
}

// 1 文字の入力行の文字は controller が先に跳び先の文字として読む（answered_jump）。
[[nodiscard]] std::expected<JumpCharacter, core::ExFailure> inserted_of(const JumpCharacter &line,
                                                                        std::string_view /*text*/)
{
    return line;
}

// ごみ箱の問いの文字は controller が先に答えとして読む（answered_trash）。
[[nodiscard]] std::expected<TrashQuestion, core::ExFailure>
inserted_of(const TrashQuestion &question, std::string_view /*text*/)
{
    return question;
}

template <typename Input>
[[nodiscard]] CommandInput edited_of(const Input &input, core::CommandEdit edit)
{
    return input.edited(edit);
}

[[nodiscard]] CommandInput edited_of(const SubstituteQuestion &question, core::CommandEdit /*edit*/)
{
    return question;
}

[[nodiscard]] CommandInput edited_of(const JumpCharacter &line, core::CommandEdit /*edit*/)
{
    return line;
}

[[nodiscard]] CommandInput edited_of(const TrashQuestion &question, core::CommandEdit /*edit*/)
{
    return question;
}

[[nodiscard]] std::optional<std::string> focused_of(const core::SearchLine & /*line*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<std::string> focused_of(const SubstituteQuestion & /*question*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<std::string> focused_of(const JumpCharacter & /*line*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<std::string> focused_of(const TrashQuestion & /*question*/)
{
    return std::nullopt;
}

[[nodiscard]] std::optional<std::string> focused_of(const core::CommandLine &line)
{
    if (!line.completion_index().has_value())
    {
        return std::nullopt;
    }
    return std::string(line.text());
}

[[nodiscard]] std::optional<std::string> focused_of(const core::CommandPalette &palette)
{
    const auto chosen = palette.choice_at(palette.selected());
    if (!chosen.has_value())
    {
        return std::nullopt;
    }
    switch (chosen.value().kind)
    {
    case core::CommandChoiceKind::execute:
        return chosen.value().command;
    case core::CommandChoiceKind::open:
    case core::CommandChoiceKind::operate:
    case core::CommandChoiceKind::fill:
    case core::CommandChoiceKind::land:
        return std::nullopt;
    }
    std::unreachable();
}
} // namespace

core::InputLineView input_line_of(const CommandInput &input)
{
    return std::visit([](const auto &value) { return view_of(value); }, input);
}

core::InputLinePrompt input_line_prompt_of(const CommandInput &input)
{
    return std::visit([](const auto &value) { return prompt_of(value); }, input);
}

std::expected<CommandInput, core::ExFailure> inserted_command(const CommandInput &input,
                                                              std::string_view text)
{
    return std::visit(
        [text](const auto &value) -> std::expected<CommandInput, core::ExFailure>
        {
            auto next = inserted_of(value, text);
            if (!next)
            {
                return std::unexpected(next.error());
            }
            return CommandInput{std::move(next).value()};
        },
        input);
}

CommandInput edited_command(const CommandInput &input, core::CommandEdit edit,
                            core::FontSize font_size)
{
    // `:` の行は今の字の大きさを持って編集する（`set fontsize=` の最初の Tab・追補の決定 4）。
    if (const auto *line = std::get_if<core::CommandLine>(&input))
    {
        return line->with_font_size(font_size).edited(edit);
    }
    return std::visit([edit](const auto &value) -> CommandInput { return edited_of(value, edit); },
                      input);
}

bool overflows_command(const CommandInput &input)
{
    return std::visit([](const auto &value) { return overflows_of(value); }, input);
}

CommandInput recalled_command(const CommandInput &input, const core::InputHistory &ex,
                              const core::InputHistory &search, core::CommandEdit direction)
{
    return std::visit([&ex, &search, direction](const auto &value)
                      { return recalled_of(value, ex, search, direction); }, input);
}

bool recalls_command(const CommandInput &input, const core::InputHistory &ex,
                     const core::InputHistory &search, core::CommandEdit direction)
{
    return std::visit([&ex, &search, direction](const auto &value)
                      { return recalls_of(value, ex, search, direction); }, input);
}

namespace
{
[[nodiscard]] bool font_candidate_of(const core::CommandLine &line)
{
    return line.completion_index().has_value() &&
           core::listed_font_value(line.text(), line.fonts());
}

[[nodiscard]] bool font_candidate_of(const core::CommandPalette &palette)
{
    const auto chosen = palette.choice_at(palette.selected());
    return chosen.has_value() && chosen.value().previews;
}

[[nodiscard]] bool font_candidate_of(const core::SearchLine & /*line*/)
{
    return false;
}

[[nodiscard]] bool font_candidate_of(const SubstituteQuestion & /*question*/)
{
    return false;
}

[[nodiscard]] bool font_candidate_of(const JumpCharacter & /*line*/)
{
    return false;
}

[[nodiscard]] bool font_candidate_of(const TrashQuestion & /*question*/)
{
    return false;
}
} // namespace

bool focused_font_candidate(const CommandInput &input)
{
    return std::visit([](const auto &value) { return font_candidate_of(value); }, input);
}

std::optional<std::string> focused_command_of(const CommandInput &input)
{
    return std::visit([](const auto &value) { return focused_of(value); }, input);
}

bool wants_font_families(const CommandInput &input)
{
    return std::visit([](const auto &value) { return wants_fonts(value); }, input);
}

CommandInput with_font_families(const CommandInput &input, const core::FontFamilies &fonts)
{
    return std::visit([&fonts](const auto &value) { return fonts_given(value, fonts); }, input);
}
} // namespace nenenib::application
