#include "ExResult.hpp"
#include "ExAddressKind.hpp"
#include "ExArgumentRanges.hpp"
#include "ExCommandAddress.hpp"
#include "ExSetCommand.hpp"
#include "ExSetText.hpp"
#include "PaneDimension.hpp"
#include "PaneResize.hpp"
#include "PaneResizeStep.hpp"
#include "PaneSizing.hpp"

#include "ExDocumentName.hpp"
#include "ExDocumentPath.hpp"
#include "ExDocumentSaves.hpp"
#include "ExFeatureOptions.hpp"
#include "ExNumberValue.hpp"
#include "ExOptionLetter.hpp"
#include "ExWhichWrapOption.hpp"
#include "ExWindowOptions.hpp"
#include "Minimap.hpp"

#include "AppIdentity.hpp"
#include "AsciiCase.hpp"
#include "BuiltinThemes.hpp"
#include "CaretGlide.hpp"
#include "DisplayLanguageNames.hpp"
#include "DocumentFormat.hpp"
#include "DocumentFormatKind.hpp"
#include "ExCommandCandidate.hpp"
#include "ExDelmarksCommand.hpp"
#include "ExLineCommand.hpp"
#include "ExLineRequest.hpp"
#include "ExMapCommand.hpp"
#include "ExPaletteName.hpp"
#include "ExRange.hpp"
#include "ExReloadCommand.hpp"
#include "ExSortCommand.hpp"
#include "ExSplitCommand.hpp"
#include "ExSubstituteCommand.hpp"
#include "ExTabCommand.hpp"
#include "ExViewCommand.hpp"
#include "ExWindowName.hpp"
#include "FeatureCosts.hpp"
#include "FeatureStorage.hpp"
#include "FinderPreview.hpp"
#include "FontSize.hpp"
#include "FontValueCandidates.hpp"
#include "IndentGuide.hpp"
#include "IndentGuideStyle.hpp"
#include "InputText.hpp"
#include "Invisibles.hpp"
#include "LanguageTable.hpp"
#include "Utf8.hpp"
#include "VimSearchHighlight.hpp"
#include "VirtualColumn.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>

namespace nenenib::core
{
namespace
{
using detail::ex_trimmed;

[[nodiscard]] DisplayText theme_message(const EditorSettings &settings, Appearance appearance)
{
    std::string message = "colorscheme=" + std::string(selected_theme(settings, appearance).name);
    if (!settings.theme.has_value())
    {
        message += " (system)";
    }
    return DisplayText::parse(message).value();
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> colorscheme(std::string_view name,
                                                                       EditorSettings settings,
                                                                       Appearance appearance,
                                                                       const ThemeCatalog &themes)
{
    if (name.empty())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        theme_message(settings, appearance)};
    }
    if (name == "system")
    {
        settings.theme = std::nullopt;
        return ExResult{settings, std::nullopt, std::nullopt, theme_message(settings, appearance)};
    }
    const auto parsed = ThemeName::parse(name);
    if (!parsed)
    {
        return std::unexpected(ExFailure::unknown_theme);
    }
    const auto found = themes.find(parsed.value());
    if (!found)
    {
        return std::unexpected(found.error());
    }
    settings.theme = found.value();
    return ExResult{settings, std::nullopt, std::nullopt, theme_message(settings, appearance)};
}

// 命令の名前の省略は Vim 9.1 のとおり「最短の形から完全な形までの前方一致」の 1 つ。タブ・一覧・
// 保存と終了の表と `:nohlsearch` が同じ判定を使う（Issue #501）。
[[nodiscard]] bool abbreviates(std::string_view input, std::string_view name,
                               std::size_t shortest) noexcept
{
    return input.size() >= shortest && name.starts_with(input);
}

// `:se[t]` `:setl[ocal]` `:setg[lobal]`（#1561）の層。文書ごとの層を持つのは字下げの 4 つだけで、
// ほかの option は局所と大域の命令も `:set` と同じに読む（Vim 9.1 の実測: `:setl ic` `:setg ic` も
// 受けて流す）。`:set` の族でなければ値なし。
[[nodiscard]] std::optional<ExSetScope> set_scope_of(std::string_view name) noexcept
{
    constexpr std::size_t set_shortest = 2;
    constexpr std::size_t scoped_shortest = 4;
    static_assert(address_listed("set", set_shortest) &&
                      address_listed("setlocal", scoped_shortest) &&
                      address_listed("setglobal", scoped_shortest),
                  "every Ex command name needs a row in ex_command_addresses");
    if (abbreviates(name, "set", set_shortest))
    {
        return ExSetScope::both;
    }
    if (abbreviates(name, "setlocal", scoped_shortest))
    {
        return ExSetScope::document;
    }
    if (abbreviates(name, "setglobal", scoped_shortest))
    {
        return ExSetScope::standard;
    }
    return std::nullopt;
}

[[nodiscard]] bool is_set_command(std::string_view name) noexcept
{
    return set_scope_of(name).has_value();
}

// `:noh[lsearch]`（最短は `noh`・`:no` は Vim では noremap）。
constexpr std::string_view nohlsearch_name = "nohlsearch";
constexpr std::size_t nohlsearch_shortest = 3;
static_assert(address_listed(nohlsearch_name, nohlsearch_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] bool is_digit(char letter) noexcept
{
    return letter >= '0' && letter <= '9';
}

[[nodiscard]] bool is_letter(char letter) noexcept
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z');
}

[[nodiscard]] std::size_t leading(std::string_view text, bool (*accepts)(char) noexcept) noexcept
{
    std::size_t length = 0;
    while (length < text.size() && accepts(text.at(length)))
    {
        ++length;
    }
    return length;
}

// 窓の命令の名前の表（ADR 0148 の決定 5）。`:on[ly]` は Vim と同じ最短の形。
constexpr std::array<ExWindowName, 1> window_names{{{"only", 2, ExWindowCommand::only}}};
static_assert(addresses_listed(window_names),
              "every Ex command name needs a row in ex_command_addresses");

// 窓の命令。名前が表に当たらなければ値なし（ほかの命令として扱う）。範囲の形（`:2only`）と
// 引数（`!` を含む）は unsupported_argument。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
window_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    const auto name = text.substr(range, letters);
    const auto row = std::ranges::find_if(
        window_names, [name](const ExWindowName &entry)
        { return name.size() >= entry.shortest && entry.name.starts_with(name); });
    if (row == window_names.end())
    {
        return std::nullopt;
    }
    if (range > 0 || !ex_trimmed(text.substr(range + letters)).empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(row->name).value()};
    result.window = row->command;
    return result;
}

// `:res[ize] [N|+N|-N]` と `:vert[ical] res[ize] ...`（ADR 0148 の 2026-11-22 の追補の決定 4・Vim
// 9.1 の実測）。引数なしは最大、N はその数ちょうど（0 は最小）、+N / -N は足し引き。`:vertical` は
// `resize` の前だけを受け、ほかの命令の前の `:vertical` は今までどおりどの行にも当たらない。範囲の
// 形（`:3resize`）は unsupported_argument、読めない引数は invalid_argument。
constexpr std::string_view resize_name = "resize";
constexpr std::size_t resize_shortest = 3;
static_assert(address_listed(resize_name, resize_shortest),
              "every Ex command name needs a row in ex_command_addresses");
constexpr std::string_view vertical_name = "vertical";
constexpr std::size_t vertical_shortest = 4;
static_assert(address_listed(vertical_name, vertical_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<PaneSizing> resize_sizing_of(std::string_view argument,
                                                         PaneDimension dimension)
{
    if (argument.empty())
    {
        return PaneSizing{PaneResize::maximize, dimension, 1};
    }
    const char sign = argument.front();
    const PaneResize resize = sign == '+'   ? PaneResize::grow
                              : sign == '-' ? PaneResize::shrink
                                            : PaneResize::set;
    const std::string_view digits = resize == PaneResize::set ? argument : argument.substr(1);
    std::int32_t cells = 0;
    const auto *const last = digits.data() + digits.size();
    const auto [end, error] = std::from_chars(digits.data(), last, cells);
    if (digits.empty() || !is_digit(digits.front()) || error != std::errc{} || end != last)
    {
        return std::nullopt;
    }
    return PaneSizing{resize, dimension, cells};
}

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
resize_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    std::string_view rest = text.substr(range);
    std::size_t letters = leading(rest, is_letter);
    PaneDimension dimension = PaneDimension::height;
    if (abbreviates(rest.substr(0, letters), vertical_name, vertical_shortest))
    {
        rest = ex_trimmed(rest.substr(letters));
        letters = leading(rest, is_letter);
        dimension = PaneDimension::width;
    }
    if (!abbreviates(rest.substr(0, letters), resize_name, resize_shortest))
    {
        return std::nullopt;
    }
    if (range > 0)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const auto sizing = resize_sizing_of(ex_trimmed(rest.substr(letters)), dimension);
    if (!sizing.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(resize_name).value()};
    result.resize = sizing.value();
    return result;
}
// `:ha[rdcopy]`（ADR 0177 の決定 1・最短は Vim と同じ `ha`）。アクティブな文書の印刷の要求で、
// 設定は変えない。引数（`> file.ps` の PostScript など）・`!`・範囲の形は unsupported_argument
// （決定 9 の後続）。名前が当たらなければ値なし（ほかの命令として扱う）。
constexpr std::string_view hardcopy_name = "hardcopy";
constexpr std::size_t hardcopy_shortest = 2;
static_assert(address_listed(hardcopy_name, hardcopy_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
print_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), hardcopy_name, hardcopy_shortest))
    {
        return std::nullopt;
    }
    if (range > 0 || !ex_trimmed(text.substr(range + letters)).empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(hardcopy_name).value()};
    result.print = ExPrintRequest::active_document;
    return result;
}

// `:LspLog`（ADR 0160 の 2026-11-22 の追補・LSP 段 S8・Neovim と同じ名前）。言語サーバーの記録を
// 無題のタブに写して開く要求で、設定は変えない。名前は大小を区別し、略さない（Neovim の利用者の
// 命令は名前の全部で打つ）。引数・`!`・範囲の形は unsupported_argument。名前が当たらなければ
// 値なし（ほかの命令として扱う）。
constexpr std::string_view lsp_log_name = "LspLog";
static_assert(address_listed(lsp_log_name, lsp_log_name.size()),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
lsp_log_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (text.substr(range, letters) != lsp_log_name)
    {
        return std::nullopt;
    }
    if (range > 0 || !ex_trimmed(text.substr(range + letters)).empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(lsp_log_name).value()};
    result.lsp = ExLspRequest::log;
    return result;
}

// `:ve[rsion]`（施主決定 D90・最短は Vim と同じ `ve`）。Vim は版と機能の一覧を
// 複数行で出すが、Nib は F1 の操作「バージョン情報」と同じ 1 行
// （core::app_about_line）を答えの文にして知らせるだけで、設定も窓も変えない
// （ADR 0078 の追補）。引数・`!`・範囲の形は unsupported_argument。名前が
// 当たらなければ値なし（ほかの命令として扱う）。
constexpr std::string_view version_name = "version";
constexpr std::size_t version_shortest = 2;
static_assert(address_listed(version_name, version_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
version_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), version_name, version_shortest))
    {
        return std::nullopt;
    }
    if (range > 0 || !ex_trimmed(text.substr(range + letters)).empty())
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    // 名乗りの文は固定の ASCII と「©」「·」だけなので parse は必ず成功する（不変条件・ARC-010）。
    return ExResult{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(app_about_line()).value()};
}

// `:sy[ntax]`（最短は Vim と同じ `sy`）と引数 `on` `off` `?`・引数なし（ADR 0156 の追補・#829）。
// 構文の色は文書の値で設定に載せないので settings は空。問いの文言は今の値を知る controller が
// `syntax=on` / `syntax=off` に書き換える。ほかの引数（`enable` など）は E474、範囲の形は
// unsupported_argument。名前が当たらなければ値なし（ほかの命令として扱う）。
constexpr std::string_view syntax_name = "syntax";
constexpr std::size_t syntax_shortest = 2;
static_assert(address_listed(syntax_name, syntax_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
syntax_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), syntax_name, syntax_shortest))
    {
        return std::nullopt;
    }
    if (range > 0)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const std::string_view argument = ex_trimmed(text.substr(range + letters));
    std::optional<bool> enabled;
    if (argument == "on")
    {
        enabled = true;
    }
    else if (argument == "off")
    {
        enabled = false;
    }
    else if (!argument.empty() && argument != "?")
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(syntax_name).value()};
    result.syntax = ExSyntaxRequest{enabled};
    return result;
}

// `:preview` と引数 `full` `side` `off` `?`・引数なし（ADR 0155 の改訂 16・#1052）。Vim の
// `:prev[ious]`
// と重ならないよう省略は認めない（完全な名前だけ）。見せ方は窓の値で設定に載せないので settings
// は空。問いの文言は今の見せ方を知る controller が `preview=…` に書き換える。ほかの引数は
// E474、範囲の形は unsupported_argument。名前が当たらなければ値なし（ほかの命令として扱う）。
constexpr std::string_view preview_name = "preview";
static_assert(address_listed(preview_name, preview_name.size()),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
preview_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (text.substr(range, letters) != preview_name)
    {
        return std::nullopt;
    }
    if (range > 0)
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const std::string_view argument = ex_trimmed(text.substr(range + letters));
    ExPreviewRequest request = ExPreviewRequest::show;
    if (argument == "full")
    {
        request = ExPreviewRequest::full;
    }
    else if (argument == "side")
    {
        request = ExPreviewRequest::side;
    }
    else if (argument == "off")
    {
        request = ExPreviewRequest::off;
    }
    else if (!argument.empty() && argument != "?")
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(preview_name).value()};
    result.preview = request;
    return result;
}

constexpr std::array<ExPaletteName, 6> palette_names{{
    {"edit", 1, PaletteScope::files},
    {"buffer", 1, PaletteScope::tabs},
    {"ls", 2, PaletteScope::tabs},
    {"files", 5, PaletteScope::tabs},
    {"buffers", 7, PaletteScope::tabs},
    // `:marks [字の列]`（#1932・ADR 0197 の決定 1）。引数は `'` の一覧の検索の文字。
    {"marks", 5, PaletteScope::marks},
}};
static_assert(addresses_listed(palette_names),
              "every Ex command name needs a row in ex_command_addresses");

// !・範囲・+cmd を普通の名前として消費しない。引数の直接実行はせず、共通の一覧へ渡す。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
palette_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    const auto name = text.substr(range, letters);
    const auto row =
        std::ranges::find_if(palette_names, [name](const ExPaletteName &entry)
                             { return abbreviates(name, entry.name, entry.shortest); });
    if (row == palette_names.end())
    {
        return std::nullopt;
    }
    const auto suffix = text.substr(range + letters);
    const auto query = ex_trimmed(suffix);
    if (range > 0 || (!suffix.empty() && suffix.front() != ' ') || query.starts_with('!') ||
        query.starts_with('+'))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return ExResult{std::nullopt, std::nullopt,
                    std::nullopt, DisplayText::parse(row->name).value(),
                    std::nullopt, ExPaletteRequest{row->scope, std::string(query)}};
}

// `:gr[ep] {pattern}`（ADR 0167 の決定 1・最短は Vim と同じ `gr`）。名前の後の空白を飛ばした残りの
// 全部が検索語で（区切りは無い・行の末尾の空白は evaluate_ex が落とす）、Ctrl+P の面を出どころ `!`
// （project_hits）のその入力で開く。検索語が空なら空の `!` の面。`!`・範囲・名前に続く空白でない
// 文字は unsupported_argument。名前が当たらなければ値なし（ほかの命令として扱う）。
constexpr std::string_view grep_name = "grep";
constexpr std::size_t grep_shortest = 2;
static_assert(address_listed(grep_name, grep_shortest),
              "every Ex command name needs a row in ex_command_addresses");

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
grep_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), grep_name, grep_shortest))
    {
        return std::nullopt;
    }
    const auto suffix = text.substr(range + letters);
    if (range > 0 || (!suffix.empty() && suffix.front() != ' '))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const auto first = suffix.find_first_not_of(' ');
    const auto pattern =
        first == std::string_view::npos ? std::string_view{} : suffix.substr(first);
    return ExResult{
        std::nullopt, std::nullopt,
        std::nullopt, DisplayText::parse(grep_name).value(),
        std::nullopt, ExPaletteRequest{PaletteScope::project_hits, std::string(pattern)}};
}

constexpr std::array<ExDocumentName, 12> document_names{{
    {"write", 1, ExDocumentVerb::write, ExDocumentVerb::write},
    {"quit", 1, ExDocumentVerb::quit, ExDocumentVerb::quit_force},
    {"qall", 2, ExDocumentVerb::quit_all, ExDocumentVerb::quit_all_force},
    {"quitall", 5, ExDocumentVerb::quit_all, ExDocumentVerb::quit_all_force},
    {"wq", 2, ExDocumentVerb::write_quit, ExDocumentVerb::write_quit},
    {"xit", 1, ExDocumentVerb::update_quit, ExDocumentVerb::update_quit},
    {"exit", 3, ExDocumentVerb::update_quit, ExDocumentVerb::update_quit},
    {"update", 2, ExDocumentVerb::update, ExDocumentVerb::update},
    {"saveas", 3, ExDocumentVerb::save_as, ExDocumentVerb::save_as},
    // 全部のタブを書く 3 つ（#2202）。`!` は同じ条件。
    {"wall", 2, ExDocumentVerb::write_tabs, ExDocumentVerb::write_tabs},
    {"wqall", 3, ExDocumentVerb::write_quit_tabs, ExDocumentVerb::write_quit_tabs},
    {"xall", 2, ExDocumentVerb::write_quit_tabs, ExDocumentVerb::write_quit_tabs},
}};
static_assert(addresses_listed(document_names),
              "every Ex command name needs a row in ex_command_addresses");

// ファイル名の引数を受けない条件（`:q file` `:qa file` `:wa file` `:wqa file`）。`!` つきは
// overwrites の側で断る。
[[nodiscard]] bool refuses_path(ExDocumentVerb verb) noexcept
{
    return verb == ExDocumentVerb::quit || verb == ExDocumentVerb::quit_all ||
           verb == ExDocumentVerb::write_tabs || verb == ExDocumentVerb::write_quit_tabs;
}

[[nodiscard]] std::expected<ExDocumentRequest, ExFailure>
document_request(ExDocumentVerb verb, std::string_view suffix, bool forced)
{
    const auto argument = ex_trimmed(suffix);
    if (argument.empty())
    {
        if (verb == ExDocumentVerb::save_as)
        {
            return std::unexpected(ExFailure::unsupported_argument);
        }
        // 引数なしの `!` の付いた保存（`:w!` `:wq!` `:x!` `:up!`）は外の変更の問いを飛ばす印
        // （ADR 0202 の決定 6 と 2026-12-07 の追補）。
        return ExDocumentRequest{verb, std::nullopt, forced && saves_current(verb)};
    }
    if ((forced && !overwrites(verb)) || !suffix.starts_with(' ') || refuses_path(verb))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    auto path = ex_document_path(argument);
    if (!path)
    {
        return std::unexpected(path.error());
    }
    return ExDocumentRequest{verb, std::move(path).value(), forced};
}

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
document_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    const auto name = text.substr(range, letters);
    const auto row =
        std::ranges::find_if(document_names, [name](const ExDocumentName &entry)
                             { return abbreviates(name, entry.name, entry.shortest); });
    if (row == document_names.end())
    {
        return std::nullopt;
    }
    auto suffix = text.substr(range + letters);
    const bool forced = suffix.starts_with('!');
    if (range > 0 || (forced && !row->forced.has_value()))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    const auto verb = forced ? row->forced.value_or(row->verb) : row->verb;
    auto request = document_request(verb, forced ? suffix.substr(1) : suffix, forced);
    if (!request)
    {
        return std::unexpected(request.error());
    }
    return ExResult{std::nullopt,
                    std::nullopt,
                    std::nullopt,
                    DisplayText::parse(row->name).value(),
                    std::nullopt,
                    std::nullopt,
                    std::move(request).value()};
}

// `:nohlsearch` と短縮形の `:noh` `:nohl` … は次の検索まで強調を止めるだけで、設定は変えない。
// 引数があれば値なし（ほかの命令として扱う）。名前と引数の切り出しは evaluate_ex と同じ最初の空白。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
nohlsearch_command(std::string_view text)
{
    const auto space = text.find(' ');
    const auto name = text.substr(0, space);
    const auto argument =
        space == std::string_view::npos ? std::string_view{} : ex_trimmed(text.substr(space + 1));
    if (!abbreviates(name, nohlsearch_name, nohlsearch_shortest) || !argument.empty())
    {
        return std::nullopt;
    }
    return detail::ex_highlight_result(VimSearchHighlight::suspended);
}

// colorscheme と set のほかの命令の解析関数の表（Issue #1199・CPP-012・ADR 0022 の追補）。上から
// 見て最初に値を返した行が勝つ（数字だけ・`$` だけの行は範囲だけの行で、ここへ来ない・#2048）。
// `print_command`（`:ha[rdcopy]`）は `document_command` の前、`reload_command`（`:e!`）は
// `palette_command`（`:e` の面）の前。行を足すときは解析関数を 1 つ書いて
// ここに 1 行足す（無名名前空間の関数を書き忘れると -Wunused-function で落ちる）。
using ExCommandParser =
    std::optional<std::expected<ExResult, ExEvaluationFailure>> (*)(std::string_view);
constexpr std::array<ExCommandParser, 18> command_parsers{
    nohlsearch_command, map_command,           syntax_command,  preview_command, tab_command,
    window_command,     split_command,         resize_command,  reload_command,  palette_command,
    grep_command,       print_command,         version_command, lsp_log_command, delmarks_command,
    view_command,       check_outside_command, document_command};

// 表のどの行にも当たらなければ unknown_command。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> remaining_command(std::string_view text)
{
    for (const ExCommandParser parser : command_parsers)
    {
        auto parsed = parser(text);
        if (parsed.has_value())
        {
            return std::move(parsed).value();
        }
    }
    return std::unexpected(ExFailure::unknown_command);
}

// 行を書き換える命令の答えの頭（ADR 0168）。命令は入力行の上限（4096 バイト）まで長くなるので、
// 知らせの 1 行に切る（命令は request の全文で流し、この文は表示にしか使わない・#1616）。
// evaluate_ex が制御文字と壊れた UTF-8 を先に断り、命令は空でないので、切った文は必ず受かる
// （不変条件・ARC-010）。
[[nodiscard]] ExResult edit_command_result(std::string_view text)
{
    return ExResult{std::nullopt, std::nullopt, std::nullopt, clipped_display_text(text).value()};
}

// `:s` の族（ADR 0168 の決定 1）。range は範囲の字面（無ければ今の行）。`:s` の族でなければ値なし。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
substitute_result(std::string_view text, std::optional<ExRange> range)
{
    auto parsed = substitute_command(text);
    if (!parsed.has_value())
    {
        return std::nullopt;
    }
    if (!parsed.value())
    {
        return std::unexpected(parsed.value().error());
    }
    ExResult result = edit_command_result(text);
    result.substitute = std::move(parsed).value().value();
    result.substitute.value().range = std::move(range);
    return result;
}

// `:d` `:y` と `:g` `:v`（ADR 0168 の段 3a）と行の命令（#2193）と `:r`（#2320）。range は範囲の字面
// （無ければ `:d` `:y` は今の行・`:g` は本文の全体）。どれでもなければ値なし。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
lines_result(std::string_view text, const std::optional<ExRange> &range)
{
    if (auto global = global_command(text))
    {
        if (!global.value())
        {
            return std::unexpected(global.value().error());
        }
        ExResult result = edit_command_result(text);
        result.global = std::move(global).value().value();
        result.global.value().range = range;
        return result;
    }
    if (auto read = read_command(text))
    {
        if (!read.value())
        {
            return std::unexpected(read.value().error());
        }
        ExResult result = edit_command_result(text);
        result.read = std::move(read).value().value();
        result.read.value().range = range;
        return result;
    }
    auto lines = lines_command(text);
    if (!lines.has_value())
    {
        return std::nullopt;
    }
    if (!lines.value())
    {
        return std::unexpected(lines.value().error());
    }
    ExResult result = edit_command_result(text);
    result.lines = std::move(lines).value().value();
    result.lines.value().range = range;
    result.lines.value().address_kind = ex_address_kind(text);
    return result;
}

// 命令の字面が `|` を自分で読むか（`:s` の族と `:g`・区切りの間の `|` は文字。`:grep` は行の残りの
// 全部が検索語・ADR 0167 の決定 1。`:sort` はパターンの中の `|` が文字・#2435）。
[[nodiscard]] bool takes_bar(std::string_view command)
{
    return substitute_command(command).has_value() || global_command(command).has_value() ||
           is_sort_command(command) || grep_command(command).has_value();
}

// 行を書き換える命令（`:s` の族・`:d` `:y`・`:g`）。どれでもなければ値なし。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
line_edit_result(std::string_view text, std::optional<ExRange> range)
{
    if (auto lined = lines_result(text, range))
    {
        return lined;
    }
    return substitute_result(text, std::move(range));
}

// 範囲のない 1 命令（`colorscheme` `set` と表の命令）。範囲の後ろの命令もここを通す。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
unranged_command(std::string_view text, const EditorSettings &settings, const ExWindowState &window,
                 const ThemeCatalog &themes)
{
    if (auto edited = line_edit_result(text, std::nullopt))
    {
        return std::move(edited).value();
    }
    const auto space = text.find_first_of(" \t");
    const auto name = text.substr(0, space);
    const auto argument = detail::ex_uncommented(
        space == std::string_view::npos ? std::string_view{} : ex_trimmed(text.substr(space + 1)));
    // 省略（`:colo`）は受けないが、範囲つきの `:2colo x` は Vim と同じ E481 にするので、番地の表は
    // Vim の最短 4 を持つ（実測・#2343）。
    static_assert(address_listed("colorscheme", 4),
                  "every Ex command name needs a row in ex_command_addresses");
    if (name == "colorscheme")
    {
        return colorscheme(argument, settings, window.system_appearance, themes);
    }
    if (const auto scope = set_scope_of(name))
    {
        ExWindowState scoped = window;
        scoped.set_scope = scope.value();
        return detail::ex_set_command(argument, settings, scoped);
    }
    return remaining_command(text);
}

// ------------------------------------------------ 範囲（ADR 0022 の追補 #1526）

// VISUAL の `:` が入力行の先に置く範囲（Vim の op_colon）。
constexpr std::string_view visual_range = "'<,'>";

// 行の先の範囲の長さ（範囲を読むのは parsed_ex_range の 1 本・ADR 0168 の決定 1）。
[[nodiscard]] std::size_t range_length(std::string_view text)
{
    return parsed_ex_range(text).second;
}

// `%` の直後に区切りでない字が続くか。Vim は `%` の直後で番地を終え、続きを命令として読んで断る
// （`:% 2` `:%+1` `:%%` は E492・`:%,5` `:1,%` は受ける・実測 #2048）。マークの名前の `%`
// と検索のパターンの中の `%`（`:/a%b/`・#2084）は数えない。
[[nodiscard]] bool percent_followed(std::string_view text) noexcept
{
    std::size_t at = 0;
    while (at + 1 < text.size())
    {
        const std::size_t search = ex_address_search_length(text.substr(at));
        if (search > 0 || text[at] == '\'')
        {
            at += std::max<std::size_t>(search, 2);
            continue;
        }
        if (text[at] == '%' && text[at + 1] != ',' && text[at + 1] != ';')
        {
            return true;
        }
        ++at;
    }
    return false;
}

// 範囲だけの行（`:N` `:$` `:+2` `:'a` `:1,3` `:1 2` `:.,.+N`・ADR 0022 の追補 #847 / #1526 /
// #2048）。番地の列をそのまま要求に置き、行に解くのは engine（Vim の ex_range_without_command）。
// `'<,'>` だけの行は何もしない（Vim は VISUAL の `:` の確定でキャレットを選択の先の端に残し、
// VISUAL の外で打ってもマークを見ない・実測）ので、番地の無い要求を置く。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> range_only(std::string_view text)
{
    if (percent_followed(text))
    {
        return std::unexpected(ExFailure::unknown_command);
    }
    ExResult result{std::nullopt, std::nullopt, std::nullopt, clipped_display_text(text).value()};
    result.line = ExLineRequest{text == visual_range ? ExRange{} : parsed_ex_range(text).first};
    return result;
}

// 範囲つきの行（ADR 0022 の追補 #1526）。範囲が無ければ値なし。範囲だけなら range_only。
// 範囲を取らない命令（ex_address_kind の none）は、引数を読む前に no_range_allowed（Vim と同じ順・
// #2343）。ほかの命令は範囲なしで評価し、失敗ならその失敗、受けたら Nib がまだ範囲つきの形を
// 持たないので unsupported_argument。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
ranged_command(std::string_view text, const EditorSettings &settings, const ExWindowState &window,
               const ThemeCatalog &themes)
{
    const std::size_t range = range_length(text);
    if (range == 0)
    {
        return std::nullopt;
    }
    const auto command = ex_trimmed(text.substr(range));
    if (command.empty())
    {
        return range_only(text);
    }
    if (ex_address_kind(command) == ExAddressKind::none)
    {
        return std::unexpected(ExFailure::no_range_allowed);
    }
    if (auto edited = line_edit_result(command, parsed_ex_range(text).first))
    {
        return std::move(edited).value();
    }
    const auto evaluated = unranged_command(command, settings, window, themes);
    if (!evaluated)
    {
        return std::unexpected(evaluated.error());
    }
    return std::unexpected(ExFailure::unsupported_argument);
}
// 候補は命令の完全な形だけで、省略の形を並べない（`nohlsearch` は 1 つ・Issue #501）。
// 問いの形（`set clipboard?` `set explorer?` `set root?` `set lsp?`）は並べない（`?`
// は操作の一覧の印と重なる）。
constexpr std::array<std::string_view, 92> fixed_candidates{"colorscheme",
                                                            fontsize_command,
                                                            guifont_command,
                                                            "set incsearch",
                                                            "set noincsearch",
                                                            "set hlsearch",
                                                            "set nohlsearch",
                                                            "set guide",
                                                            "set noguide",
                                                            "tabs",
                                                            "tabnew",
                                                            "tabnext",
                                                            "tabprevious",
                                                            "tabclose",
                                                            "set wrap",
                                                            "set nowrap",
                                                            "set display=grid",
                                                            "set display=text",
                                                            nohlsearch_name,
                                                            "only",
                                                            "set filetype=",
                                                            "set ft=",
                                                            "syntax on",
                                                            "syntax off",
                                                            "set clipboard=unnamed",
                                                            "set clipboard=",
                                                            "set explorer",
                                                            "set noexplorer",
                                                            "set root=",
                                                            "set root=.",
                                                            "set lsp",
                                                            "set nolsp",
                                                            "set ignorecase",
                                                            "set noignorecase",
                                                            "set smartcase",
                                                            "set nosmartcase",
                                                            "set wrapscan",
                                                            "set nowrapscan",
                                                            "set joinspaces",
                                                            "set nojoinspaces",
                                                            "set relativenumber",
                                                            "set norelativenumber",
                                                            "set autoindent",
                                                            "set noautoindent",
                                                            "set shiftwidth=",
                                                            "set expandtab",
                                                            "set noexpandtab",
                                                            "set shiftround",
                                                            "set noshiftround",
                                                            "set smartindent",
                                                            "set nosmartindent",
                                                            "set whichwrap=",
                                                            "set restorewindow",
                                                            "set norestorewindow",
                                                            "set caretmotion",
                                                            "set nocaretmotion",
                                                            "set caretmotiontime=",
                                                            "set caretsparks",
                                                            "set nocaretsparks",
                                                            "set paneresizestep=",
                                                            "set paneresizestepvim",
                                                            "set nopaneresizestepvim",
                                                            "set indentguidestyle=rainbow",
                                                            "set indentguidestyle=plain",
                                                            "set indentguidecolorcount=",
                                                            "set indentguidehighlightcurrent",
                                                            "set noindentguidehighlightcurrent",
                                                            "set indentguidewidth=",
                                                            "set scrolloff=",
                                                            "set language=ja",
                                                            "set language=en",
                                                            "set language=zh-hans",
                                                            "set language=system",
                                                            "set finderpreview=auto",
                                                            "set finderpreview=right",
                                                            "set finderpreview=below",
                                                            "set finderpreview=off",
                                                            "preview full",
                                                            "preview side",
                                                            "preview off",
                                                            hardcopy_name,
                                                            version_name,
                                                            lsp_log_name,
                                                            "set listeol",
                                                            "set nolisteol",
                                                            "set listtab",
                                                            "set nolisttab",
                                                            "set listwidespace",
                                                            "set nolistwidespace",
                                                            "set listspace=none",
                                                            "set listspace=trail",
                                                            "set listspace=all"};

// 引数なしで完結する命令の名前（#2221）。`file` は一覧の `files` より前（後ろだと `file` を全部
// 打っても `files` が先頭になる）。ほかは `map` の後・文書の命令の前に読み、`b` `e` `m` の先頭の
// 候補を変えない。面では前方一致のときだけ当てる（部分列で当てると `:delete` の先頭が
// `bdelete` になり、Enter でタブが閉じる）。命令を足したらここか、候補にしない理由の表
// （tests/conformance/test_probe_candidates.py の NOT_OFFERED）に足す。
constexpr std::array<ExCommandCandidate, 27> command_name_candidates{{
    {"file", true},
    {"tabedit", false},
    {"tabfirst", false},
    {"tablast", false},
    {"tabonly", false},
    {"tabmove", false},
    {"bnext", false},
    {"bprevious", false},
    {"bfirst", false},
    {"blast", false},
    {"bdelete", false},
    {"enew", false},
    {"split", false},
    {"vsplit", false},
    {"new", false},
    {"vnew", false},
    {"close", false},
    {"resize", false},
    {"vertical resize", false},
    {"grep", false},
    {"registers", false},
    {"jumps", false},
    {"changes", false},
    {"messages", false},
    {"ascii", false},
    {"pwd", false},
    {"checktime", false},
}};

[[nodiscard]] bool prefix_matches(std::optional<std::string_view> prefix, std::string_view stem,
                                  std::string_view suffix = {})
{
    if (!prefix.has_value())
    {
        return true;
    }
    const auto text = prefix.value();
    if (text.size() <= stem.size())
    {
        return stem.starts_with(text);
    }
    return text.starts_with(stem) && suffix.starts_with(text.substr(stem.size()));
}

// 引数の候補（テーマ名・字体名）の照合。命令名（stem）は区別し、引数は ASCII の大文字小文字を
// 無視する（#696・Vim 9.1 の colorscheme の補完と同じ）。
[[nodiscard]] bool argument_matches(std::optional<std::string_view> prefix, std::string_view stem,
                                    std::string_view argument)
{
    if (!prefix.has_value())
    {
        return true;
    }
    const auto text = prefix.value();
    if (text.size() <= stem.size())
    {
        return stem.starts_with(text);
    }
    return text.starts_with(stem) && ascii_prefix_ignoring_case(argument, text.substr(stem.size()));
}

// typed は面で打った字（Ex の補完と全件の一覧では空）。
void append_command_names(std::vector<std::string> &candidates,
                          std::optional<std::string_view> prefix, std::string_view typed,
                          bool before_lists)
{
    for (const ExCommandCandidate &row : command_name_candidates)
    {
        if (row.before_lists == before_lists && prefix_matches(prefix, row.name) &&
            ascii_prefix_ignoring_case(row.name, typed))
        {
            candidates.emplace_back(row.name);
        }
    }
}

void append_document_candidates(std::vector<std::string> &candidates,
                                std::optional<std::string_view> prefix)
{
    for (const ExDocumentName &name : document_names)
    {
        if (prefix_matches(prefix, name.name))
        {
            candidates.emplace_back(name.name);
        }
        // `!` で条件が変わる行（`quit!`）だけを候補にする。同じ条件の `write!` は並べない。
        if (name.forced.has_value() && name.forced.value() != name.verb &&
            prefix_matches(prefix, name.name, "!"))
        {
            candidates.emplace_back(std::string(name.name) + "!");
        }
    }
}

void append_theme_candidates(std::vector<std::string> &candidates, const ThemeCatalog &themes,
                             std::optional<std::string_view> prefix)
{
    if (prefix.has_value() && !prefix.value().starts_with("colorscheme "))
    {
        return;
    }
    for (const auto &name : themes.names())
    {
        if (argument_matches(prefix, "colorscheme ", name))
        {
            candidates.push_back("colorscheme " + name);
        }
    }
    if (argument_matches(prefix, "colorscheme ", "system"))
    {
        candidates.emplace_back("colorscheme system");
    }
}

// 言語の名前の候補は言語の命令の `=` まで打ったときだけ（全件の一覧には出さない・ADR 0154 の
// 決定 4・字体の候補と同じ形）。名前は language_name の表の順。
void append_language_names(std::vector<std::string> &candidates, std::string_view prefix,
                           const std::string &command)
{
    if (!prefix.starts_with(command))
    {
        return;
    }
    for (const auto name : all_language_names())
    {
        if (prefix_matches(prefix, command, name))
        {
            candidates.push_back(command + std::string(name));
        }
    }
}

void append_language_candidates(std::vector<std::string> &candidates, std::string_view prefix)
{
    for (const auto option : detail::ex_language_options)
    {
        append_language_names(candidates, prefix, "set " + std::string(option) + "=");
    }
}

// `features=` の名前で持つ機能の `set <名前>` `set no<名前>`（表 feature_costs の listed
// の行から作る・ ADR 0193 の決定 3・名前の別表を書かない）。
void append_listed_feature_candidates(std::vector<std::string> &candidates,
                                      std::optional<std::string_view> prefix,
                                      TypingSoundMaterial material)
{
    const auto append = [&candidates, prefix](std::string command)
    {
        if (prefix_matches(prefix, command))
        {
            candidates.push_back(std::move(command));
        }
    };
    for (const FeatureCost &row : feature_costs)
    {
        if (row.storage == FeatureStorage::listed && feature_offered(row.feature, material))
        {
            append("set " + std::string(row.name));
            append("set no" + std::string(row.name));
        }
    }
}

[[nodiscard]] std::vector<std::string> matching_candidates(const ThemeCatalog &themes,
                                                           std::optional<std::string_view> prefix,
                                                           TypingSoundMaterial material,
                                                           std::string_view typed)
{
    std::vector<std::string> candidates;
    candidates.reserve(fixed_candidates.size());
    for (const auto name : fixed_candidates)
    {
        if (prefix_matches(prefix, name))
        {
            candidates.emplace_back(name);
        }
    }
    append_listed_feature_candidates(candidates, prefix, material);
    append_command_names(candidates, prefix, typed, true);
    for (const ExPaletteName &name : palette_names)
    {
        if (prefix_matches(prefix, name.name))
        {
            candidates.emplace_back(name.name);
        }
    }
    for (const auto name : map_command_candidates())
    {
        if (prefix_matches(prefix, name))
        {
            candidates.emplace_back(name);
        }
    }
    append_command_names(candidates, prefix, typed, false);
    append_document_candidates(candidates, prefix);
    append_theme_candidates(candidates, themes, prefix);
    return candidates;
}

// 前後の空白を落とした行。閉じる区切りの無い検索の番地で終わる行（`:/foo ` の末尾の空白）だけは、
// 後ろの空白もパターンの字なので残す（#2084）。
[[nodiscard]] std::string_view search_blanks_kept(std::string_view text)
{
    const std::string_view trimmed = ex_trimmed(text);
    const auto last = text.find_last_not_of(" \t");
    if (trimmed.empty() || last + 1 == text.size())
    {
        return trimmed;
    }
    const std::string_view kept = text.substr(last + 1 - trimmed.size());
    return range_length(kept) == kept.size() ? kept : trimmed;
}
} // namespace

std::expected<ExResult, ExEvaluationFailure> evaluate_ex(std::string_view text,
                                                         const EditorSettings &settings,
                                                         Appearance system_appearance,
                                                         const ThemeCatalog &themes)
{
    return evaluate_ex(text, settings, ExWindowState{system_appearance}, themes);
}

std::expected<ExResult, ExEvaluationFailure> evaluate_ex(std::string_view text,
                                                         const EditorSettings &settings,
                                                         const ExWindowState &window,
                                                         const ThemeCatalog &themes)
{
    // 入力行と同じ上限（#1568）。入力行はあふれた行を確定させないので、ここへ来る長い文は
    // 入力行を経ない呼び出し（試験・面の候補）だけ。
    if (text.size() > input_line_limit)
    {
        return std::unexpected(ExFailure::too_long);
    }
    // Tab を読むのは `:set` 系と `:colorscheme` だけ（引数の区切り・#2326）。
    const bool tabs = detail::ex_reads_tabs(text, is_set_command);
    if (!validate_utf8(text) ||
        has_control_character(tabs ? detail::ex_without_tabs(text) : std::string(text)))
    {
        return std::unexpected(ExFailure::invalid_text);
    }
    text = search_blanks_kept(text);
    // `|` は命令の区切りで Nib は続けて流さない。`:s` と `:g` だけは区切りの間の `|` を
    // 文字として読む（パターンと置き換え・Vim の ex_substitute と ex_global・ADR 0168）。
    // 範囲の検索のパターンの中の `|` も文字（`:/a|b/`・#2084）。
    // フラグの後ろと `:g` の命令の `|` は命令の字面が断る。
    if (text.find('|') != std::string_view::npos)
    {
        const std::string_view command = text.substr(range_length(text));
        if (command.find('|') != std::string_view::npos && !takes_bar(command))
        {
            return std::unexpected(ExFailure::unknown_command);
        }
    }
    if (auto ranged = ranged_command(text, settings, window, themes))
    {
        return std::move(ranged).value();
    }
    return unranged_command(text, settings, window, themes);
}

std::optional<ExRangeWalk> ex_refused_range(std::string_view text,
                                            const ExEvaluationFailure &failure)
{
    if (failure == ExEvaluationFailure{ExFailure::invalid_text} ||
        failure == ExEvaluationFailure{ExFailure::too_long})
    {
        return std::nullopt;
    }
    const std::string_view line = search_blanks_kept(text);
    auto [range, length] = parsed_ex_range(line);
    const ExAddressKind kind = ex_address_kind(ex_trimmed(line.substr(length)));
    return ex_range_walks(range, kind) ? std::optional{ExRangeWalk{std::move(range), kind}}
                                       : std::nullopt;
}

namespace
{
// text の中の部分 part の範囲（part は text の部分列・#2326）。
[[nodiscard]] OffsetRange range_within(std::string_view text, std::string_view part) noexcept
{
    const auto begin = static_cast<std::size_t>(part.data() - text.data());
    return OffsetRange{Offset{begin}, Offset{begin + part.size()}};
}

// 範囲の無い 1 命令の名前と引数（unranged_command と同じ分け方）。範囲つきの行は値なし。
[[nodiscard]] std::optional<std::pair<std::string_view, std::string_view>>
unranged_parts(std::string_view text)
{
    if (range_length(text) != 0)
    {
        return std::nullopt;
    }
    const auto space = text.find_first_of(" \t");
    const auto argument = detail::ex_uncommented(
        space == std::string_view::npos ? std::string_view{} : ex_trimmed(text.substr(space + 1)));
    return std::pair{text.substr(0, space), argument};
}
} // namespace

std::optional<std::vector<OffsetRange>> ex_set_argument_ranges(std::string_view text)
{
    const auto parts = unranged_parts(ex_trimmed(text));
    if (!parts.has_value() || !is_set_command(parts.value().first))
    {
        return std::nullopt;
    }
    std::vector<OffsetRange> ranges;
    for (const std::string_view argument : detail::ex_set_arguments(parts.value().second))
    {
        ranges.push_back(range_within(text, argument));
    }
    return ranges;
}

std::optional<OffsetRange> ex_colorscheme_argument_range(std::string_view text)
{
    const auto parts = unranged_parts(ex_trimmed(text));
    if (!parts.has_value() || parts.value().first != "colorscheme")
    {
        return std::nullopt;
    }
    return range_within(text, parts.value().second);
}

std::vector<std::string> ex_command_candidates(const ThemeCatalog &themes,
                                               TypingSoundMaterial material, std::string_view typed)
{
    return matching_candidates(themes, std::nullopt, material, typed);
}

std::vector<std::string> command_completions(std::string_view prefix, const ThemeCatalog &themes,
                                             const FontFamilies &fonts,
                                             TypingSoundMaterial material)
{
    auto candidates = matching_candidates(themes, prefix, material, {});
    // 字体と字の大きさの値は FontValueCandidates の 1 本（ADR 0150 の 2026-12-01 の追補の決定 4）。
    auto values = font_value_candidates(prefix, fonts);
    candidates.insert(candidates.end(), std::make_move_iterator(values.begin()),
                      std::make_move_iterator(values.end()));
    append_language_candidates(candidates, prefix);
    // 字の大きさの値を並べるときは、値の無い命令そのものを並べない（巡回は 65 段・追補の決定 4）。
    if (prefix.starts_with(fontsize_command))
    {
        std::erase(candidates, std::string(fontsize_command));
    }
    return candidates;
}

DisplayText ex_failure_message(ExFailure failure)
{
    switch (failure)
    {
    case ExFailure::unknown_command:
        return DisplayText::parse("Unknown command").value();
    case ExFailure::unknown_option:
        return DisplayText::parse("E518: Unknown option").value();
    case ExFailure::unknown_theme:
        return DisplayText::parse("Unknown colorscheme (Tab lists names)").value();
    case ExFailure::invalid_font_size:
        return DisplayText::parse("Font size must be 8 to 40 pt").value();
    case ExFailure::invalid_font_family:
        return DisplayText::parse("Use set guifont=<name>:h<pt>").value();
    case ExFailure::invalid_text:
        return DisplayText::parse("Command must be a single line of UTF-8 text").value();
    case ExFailure::too_long:
        return DisplayText::parse("Command is limited to " + std::to_string(input_line_limit) +
                                  " bytes")
            .value();
    case ExFailure::unsupported_argument:
        return DisplayText::parse("Not supported").value();
    case ExFailure::invalid_argument:
        return DisplayText::parse("E474: Invalid argument").value();
    case ExFailure::no_range_allowed:
        return DisplayText::parse("E481: No range allowed").value();
    case ExFailure::letter_delimiter:
        return DisplayText::parse("E146: Regular expressions can't be delimited by letters")
            .value();
    case ExFailure::value_too_large:
        return DisplayText::parse("E1510: Value too large").value();
    case ExFailure::trailing_characters:
        return DisplayText::parse("E488: Trailing characters").value();
    case ExFailure::no_bang_allowed:
        return DisplayText::parse("E477: No ! allowed").value();
    case ExFailure::global_pattern_missing:
        return DisplayText::parse("E148: Regular expression missing from :global").value();
    case ExFailure::argument_required:
        return DisplayText::parse("E471: Argument required").value();
    case ExFailure::illegal_character:
        return DisplayText::parse("E539: Illegal character").value();
    case ExFailure::refused_option:
        return DisplayText::parse("Not supported in Nib: it changes how the text is read or saved")
            .value();
    case ExFailure::not_positive:
        return DisplayText::parse("E487: Argument must be positive").value();
    case ExFailure::mark_name_invalid:
        return DisplayText::parse("E191: Argument must be a letter or forward/backward quote")
            .value();
    }
    std::unreachable();
}
} // namespace nenenib::core
