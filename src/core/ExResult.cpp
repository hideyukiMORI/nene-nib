#include "ExResult.hpp"
#include "ExArgumentRanges.hpp"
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
#include "ExDelmarksCommand.hpp"
#include "ExLineCommand.hpp"
#include "ExLineRequest.hpp"
#include "ExMapCommand.hpp"
#include "ExPaletteName.hpp"
#include "ExRange.hpp"
#include "ExReloadCommand.hpp"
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
using detail::indent_guide_color_count_option_name;
using detail::indent_guide_highlight_current_option_name;
using detail::indent_guide_option;
using detail::indent_guide_style_option_name;
using detail::indent_guide_width_option_name;
using detail::list_eol_option_name;
using detail::list_option;
using detail::list_space_option_name;
using detail::list_tab_option_name;
using detail::list_wide_space_option_name;
using detail::listed_feature_option;
using detail::number_value;
using detail::operated;
using detail::reads_restore_window;
using detail::shift_width_refusal;
using detail::switch_message;
using detail::switch_request;
using detail::window_option;
[[nodiscard]] std::string_view trimmed(std::string_view text)
{
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos)
    {
        return {};
    }
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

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

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> set_font_size(std::string_view value,
                                                                         EditorSettings settings)
{
    const auto size = FontSize::parse(value);
    if (!size)
    {
        return std::unexpected(ExFailure::invalid_font_size);
    }
    settings.font_size = size.value();
    return ExResult{settings, std::nullopt, std::nullopt,
                    clipped_display_text("fontsize=" + std::string(value)).value()};
}

// `:h<pt>` を省いた名前だけの形は、名前が窓の読んだ字体の一覧にあるときだけ今の大きさで受ける
// （ADR 0150 の 2026-12-01 の追補の決定 7・一覧の候補 `set guifont=<名前>` の確定とプレビューが
// 同じ評価を通る）。字体は一覧の綴りで置く（ASCII の大小は区別しない）。一覧に無い名前は断る。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
listed_gui_font(std::string_view value, EditorSettings settings, const FontFamilies &fonts)
{
    const auto name = trimmed(value);
    const auto names = fonts.names();
    const auto found = std::ranges::find_if(names, [name](const std::string &listed)
                                            { return ascii_equal_ignoring_case(listed, name); });
    if (found == names.end())
    {
        return std::unexpected(ExFailure::invalid_font_family);
    }
    settings.font_family = DisplayText::parse(*found).value();
    return ExResult{settings, std::nullopt, std::nullopt,
                    clipped_display_text("guifont=" + std::string(value)).value()};
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
set_gui_font(std::string_view value, EditorSettings settings, const FontFamilies &fonts)
{
    const auto separator = value.rfind(":h");
    if (separator == std::string_view::npos)
    {
        return listed_gui_font(value, std::move(settings), fonts);
    }
    const auto family = DisplayText::parse(trimmed(value.substr(0, separator)));
    if (!family)
    {
        return std::unexpected(ExFailure::invalid_font_family);
    }
    const auto size = FontSize::parse(value.substr(separator + 2));
    if (!size)
    {
        return std::unexpected(ExFailure::invalid_font_size);
    }
    settings.font_size = size.value();
    settings.font_family = family.value();
    return ExResult{settings, std::nullopt, std::nullopt,
                    clipped_display_text("guifont=" + std::string(value)).value()};
}

// 3 値が増えたらここでコンパイルが落ちる（CPP-002）。
[[nodiscard]] std::string_view highlight_name(VimSearchHighlight highlight)
{
    switch (highlight)
    {
    case VimSearchHighlight::on:
        return "on";
    case VimSearchHighlight::off:
        return "off";
    case VimSearchHighlight::suspended:
        return "suspended";
    }
    std::unreachable();
}

// 検索の強調の 3 値は設定に載せないので settings は空のまま返す（ADR 0037 の決定 1・2）。
[[nodiscard]] ExResult highlight_result(VimSearchHighlight highlight)
{
    return ExResult{
        std::nullopt, highlight, std::nullopt,
        DisplayText::parse("hlsearch=" + std::string(highlight_name(highlight))).value()};
}

// incsearch も設定に載せず、表示名は hlsearch と同じ形（ADR 0041 の決定 6）。
[[nodiscard]] ExResult incsearch_result(bool incsearch)
{
    return ExResult{std::nullopt, std::nullopt, incsearch,
                    DisplayText::parse(incsearch ? "incsearch=on" : "incsearch=off").value()};
}

// `:set clipboard=` の値（ADR 0051 の追補（#848）の決定 A）。`unnamed` と `unnamedplus` の `,`
// 区切りの任意の組（1 つ以上）だけを受ける。Windows では `"*` と `"+` が同じ OS のクリップボード
// なので、どちらも同じ「無名と OS を同期する」になる。
[[nodiscard]] bool unnamed_clipboard_value(std::string_view value) noexcept
{
    while (true)
    {
        const std::size_t comma = value.find(',');
        const std::string_view item = value.substr(0, comma);
        if (item != "unnamed" && item != "unnamedplus")
        {
            return false;
        }
        if (comma == std::string_view::npos)
        {
            return true;
        }
        value.remove_prefix(comma + 1);
    }
}

// 無名と OS の同期も設定に載せない（決定 A）。報せは今の値を知る controller が
// `clipboard=unnamed` / `clipboard=` に書き換えるので、ここでは名前だけ。
[[nodiscard]] ExResult clipboard_result(ExClipboardRequest request)
{
    return ExResult{.settings = std::nullopt,
                    .highlight = std::nullopt,
                    .incsearch = std::nullopt,
                    .message = DisplayText::parse("clipboard").value(),
                    .clipboard = request};
}

// `clipboard=<値>` と `clipboard?`（決定 A）。`clipboard=` は外す。ほかの値は
// unsupported_argument。clipboard の option でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
clipboard_option(std::string_view option)
{
    if (option == "clipboard?")
    {
        return clipboard_result(ExClipboardRequest::show);
    }
    constexpr std::string_view name = "clipboard=";
    if (!option.starts_with(name))
    {
        return std::nullopt;
    }
    const std::string_view value = option.substr(name.size());
    if (value.empty())
    {
        return clipboard_result(ExClipboardRequest::disable);
    }
    if (!unnamed_clipboard_value(value))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return clipboard_result(ExClipboardRequest::enable);
}

[[nodiscard]] ExResult guide_result(EditorSettings settings, GuideVisibility guide)
{
    settings.guide = guide;
    switch (guide)
    {
    case GuideVisibility::shown:
        return ExResult{settings, std::nullopt, std::nullopt,
                        DisplayText::parse("guide=on").value()};
    case GuideVisibility::hidden:
        return ExResult{settings, std::nullopt, std::nullopt,
                        DisplayText::parse("guide=off").value()};
    }
    std::unreachable();
}

[[nodiscard]] ExResult wrap_result(EditorSettings settings, LineWrapping wrapping)
{
    settings.wrapping = wrapping;
    switch (wrapping)
    {
    case LineWrapping::wrap:
        return ExResult{settings, std::nullopt, std::nullopt,
                        DisplayText::parse("wrap=on").value()};
    case LineWrapping::no_wrap:
        return ExResult{settings, std::nullopt, std::nullopt,
                        DisplayText::parse("wrap=off").value()};
    }
    std::unreachable();
}

// 表示形式は文書ごとの値で設定に載せないので settings は空のまま返す（ADR 0140 の決定 3）。
[[nodiscard]] ExResult display_result(DisplayForm display)
{
    switch (display)
    {
    case DisplayForm::text:
        return ExResult{.settings = std::nullopt,
                        .highlight = std::nullopt,
                        .incsearch = std::nullopt,
                        .message = DisplayText::parse("display=text").value(),
                        .display = display};
    case DisplayForm::grid:
        return ExResult{.settings = std::nullopt,
                        .highlight = std::nullopt,
                        .incsearch = std::nullopt,
                        .message = DisplayText::parse("display=grid").value(),
                        .display = display};
    }
    std::unreachable();
}

// 言語の option の名前（ADR 0154 の決定 4）。完全な形と Vim の短い形の 2 つで、補完の候補も同じ表。
constexpr std::array<std::string_view, 2> language_options{"filetype", "ft"};

// 言語は文書ごとの値で設定に載せないので settings は空のまま返す（ADR 0154 の決定 1・4）。
// 問いの文言は今の値を知る controller が `filetype=<名前>` に書き換えるので、ここでは名前だけ。
[[nodiscard]] ExResult language_result(std::optional<Language> language)
{
    const auto message = language.has_value()
                             ? "filetype=" + std::string(language_name(language.value()))
                             : std::string("filetype");
    return ExResult{.settings = std::nullopt,
                    .highlight = std::nullopt,
                    .incsearch = std::nullopt,
                    .message = DisplayText::parse(message).value(),
                    .language = ExLanguageRequest{language}};
}

// `filetype=<名前>` `ft=<名前>` と `filetype?` `ft?`。名前が言語の表に無ければ E474（Vim は任意の
// 文字列を受けるが、Nib の言語は閉じている・決定 4 と 8）。言語の option でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
language_option(std::string_view option)
{
    for (const auto name : language_options)
    {
        if (!option.starts_with(name))
        {
            continue;
        }
        const auto rest = option.substr(name.size());
        if (rest == "?")
        {
            return language_result(std::nullopt);
        }
        if (!rest.starts_with('='))
        {
            continue;
        }
        const auto language = language_of_name(rest.substr(1));
        if (!language.has_value())
        {
            return std::unexpected(ExFailure::invalid_argument);
        }
        return language_result(language);
    }
    return std::nullopt;
}

// 保存の形の option の名前（ADR 0010 の追補 #1049 の決定 2 の (b)）。完全な形と Vim の短い形。
constexpr std::array<std::string_view, 2> encoding_options{"fileencoding", "fenc"};
constexpr std::array<std::string_view, 2> line_ending_options{"fileformat", "ff"};

// 保存の形は文書の値で設定に載せない。問いの文言は今の値を知る controller が `fileencoding=<名前>`
// `fileformat=<名前>` に書き換えるので、ここでは欄の名前だけ。
// 欄の名前（完全な形）。
[[nodiscard]] std::string_view format_option_name(DocumentFormatKind kind) noexcept
{
    switch (kind)
    {
    case DocumentFormatKind::encoding:
        return encoding_options.front();
    case DocumentFormatKind::line_ending:
        return line_ending_options.front();
    }
    std::unreachable();
}

[[nodiscard]] ExResult format_result(DocumentFormatKind kind, std::optional<DocumentFormat> chosen)
{
    return ExResult{.settings = std::nullopt,
                    .highlight = std::nullopt,
                    .incsearch = std::nullopt,
                    .message = DisplayText::parse(format_option_name(kind)).value(),
                    .format = ExFormatRequest{kind, chosen}};
}

[[nodiscard]] std::optional<DocumentFormat> format_named(DocumentFormatKind kind,
                                                         std::string_view value)
{
    switch (kind)
    {
    case DocumentFormatKind::encoding:
        return encoding_of_option_name(value).transform([](TextEncoding encoding)
                                                        { return DocumentFormat{encoding}; });
    case DocumentFormatKind::line_ending:
        return line_ending_of_option_name(value).transform([](LineEnding ending)
                                                           { return DocumentFormat{ending}; });
    }
    std::unreachable();
}

// `name=<値>` と `name?`。値が表に無ければ E474（Vim は任意の文字コードを受けるが、Nib の文字コード
// は閉じている）。欄の名前でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
format_option_of(std::string_view option, DocumentFormatKind kind,
                 std::span<const std::string_view> names)
{
    for (const auto name : names)
    {
        if (!option.starts_with(name))
        {
            continue;
        }
        const auto rest = option.substr(name.size());
        if (rest == "?")
        {
            return format_result(kind, std::nullopt);
        }
        if (!rest.starts_with('='))
        {
            continue;
        }
        const auto chosen = format_named(kind, rest.substr(1));
        if (!chosen.has_value())
        {
            return std::unexpected(ExFailure::invalid_argument);
        }
        return format_result(kind, chosen);
    }
    return std::nullopt;
}

// 文書の値の option（言語・保存の形）。どれにも当たらなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
document_option(std::string_view option)
{
    auto language = language_option(option);
    if (language.has_value())
    {
        return language;
    }
    auto encoding = format_option_of(option, DocumentFormatKind::encoding, encoding_options);
    if (encoding.has_value())
    {
        return encoding;
    }
    return format_option_of(option, DocumentFormatKind::line_ending, line_ending_options);
}

// 設定に載せない名前の option（検索の強調・incsearch・表示形式・言語・クリップボード）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> unsaved_option(std::string_view option)
{
    if (option == "hlsearch")
    {
        return highlight_result(VimSearchHighlight::on);
    }
    if (option == "nohlsearch")
    {
        return highlight_result(VimSearchHighlight::off);
    }
    if (option == "incsearch")
    {
        return incsearch_result(true);
    }
    if (option == "noincsearch")
    {
        return incsearch_result(false);
    }
    if (option == "display=text")
    {
        return display_result(DisplayForm::text);
    }
    if (option == "display=grid")
    {
        return display_result(DisplayForm::grid);
    }
    auto document = document_option(option);
    if (document.has_value())
    {
        return std::move(document).value();
    }
    auto clipboard = clipboard_option(option);
    if (clipboard.has_value())
    {
        return std::move(clipboard).value();
    }
    if (option == "noclipboard")
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return std::unexpected(ExFailure::unknown_option);
}

// `explorer=on` `explorer=off`（ADR 0162 の決定 7）。`set wrap` と同じ形の文言。
[[nodiscard]] DisplayText explorer_message(bool shown)
{
    return DisplayText::parse(shown ? "explorer=on" : "explorer=off").value();
}

[[nodiscard]] ExResult explorer_result(EditorSettings settings, bool shown)
{
    settings.explorer = shown;
    return ExResult{std::move(settings), std::nullopt, std::nullopt, explorer_message(shown)};
}

// `root=<経路>`。無ければ `root=`。256 バイトを超える経路は末尾を code point 境界で落として「…」。
[[nodiscard]] DisplayText root_message(const std::optional<FilePath> &root)
{
    std::string text = "root=";
    if (root.has_value())
    {
        text += root.value().text();
    }
    auto parsed = clipped_display_text(text);
    if (!parsed)
    {
        return DisplayText::parse("root").value();
    }
    return std::move(parsed).value();
}

// `set root=<経路>` と `set root=`（ルートを決めていない状態へ戻す）。経路の読みは `:w <file>` と
// 同じ ex_document_path の 1 本（展開しない・`\ ` だけ外す）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure> root_result(std::string_view value,
                                                                       EditorSettings settings)
{
    if (value.empty())
    {
        settings.root = std::nullopt;
    }
    else
    {
        auto path = ex_document_path(value);
        if (!path)
        {
            return std::unexpected(path.error());
        }
        settings.root = std::move(path).value();
    }
    const DisplayText message = root_message(settings.root);
    return ExResult{std::move(settings), std::nullopt, std::nullopt, message};
}

// エクスプローラーの option（ADR 0162 の決定 7）。`explorer` `root` は保存する設定で
// settings に載る。問い（`?`）は今の値を文言にするだけで settings は空。
// `root=.` は controller が解く要求。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
explorer_option(std::string_view option, const EditorSettings &settings)
{
    if (option == "explorer" || option == "noexplorer")
    {
        return explorer_result(settings, option == "explorer");
    }
    if (option == "explorer?")
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        explorer_message(settings.explorer)};
    }
    if (option == "root?")
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt, root_message(settings.root)};
    }
    if (option == "root=.")
    {
        return ExResult{.settings = std::nullopt,
                        .highlight = std::nullopt,
                        .incsearch = std::nullopt,
                        .message = DisplayText::parse("root=.").value(),
                        .root = ExRootRequest::active_document_folder};
    }
    if (!option.starts_with("root="))
    {
        return std::nullopt;
    }
    return root_result(option.substr(5), settings);
}

// `lsp` `nolsp` `lsp?`（ADR 0160 の決定 7）。保存と起動・停止は今の値を知る controller が行い、
// 報せも controller が `lsp=on` / `lsp=off` に書き換えるので、ここでは名前だけ。lsp の option で
// なければ空。
[[nodiscard]] std::optional<ExResult> lsp_option(std::string_view option)
{
    std::optional<ExLspRequest> request;
    if (option == "lsp")
    {
        request = ExLspRequest::enable;
    }
    if (option == "nolsp")
    {
        request = ExLspRequest::disable;
    }
    if (option == "lsp?")
    {
        request = ExLspRequest::show;
    }
    if (!request.has_value())
    {
        return std::nullopt;
    }
    return ExResult{.settings = std::nullopt,
                    .highlight = std::nullopt,
                    .incsearch = std::nullopt,
                    .message = DisplayText::parse("lsp").value(),
                    .lsp = request};
}

// `language=<名前>` `language?` `language`（ADR 0123 の追補 2026-11-13 の決定 8）。名前は
// listed_display_language_choices の 4 つだけで、ほか（列の無い `ko` `es` `de` と表に無い名前）は
// E474。保存と観測と解決は今の値を知る controller が行い、報せも controller が書くので、ここでは
// 名前だけ。language の option でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
display_language_option(std::string_view option)
{
    constexpr std::string_view name = "language";
    if (!option.starts_with(name))
    {
        return std::nullopt;
    }
    const auto rest = option.substr(name.size());
    std::optional<DisplayLanguageChoice> chosen;
    if (rest.starts_with('='))
    {
        chosen = display_language_choice_named(rest.substr(1));
        if (!chosen.has_value() ||
            std::ranges::find(listed_display_language_choices, chosen.value()) ==
                listed_display_language_choices.end())
        {
            return std::unexpected(ExFailure::invalid_argument);
        }
    }
    else if (!rest.empty() && rest != "?")
    {
        return std::nullopt;
    }
    return ExResult{.settings = std::nullopt,
                    .highlight = std::nullopt,
                    .incsearch = std::nullopt,
                    .message = DisplayText::parse(name).value(),
                    .display_language = ExDisplayLanguageRequest{chosen}};
}

// 検索の大小の option の名前（#1041）。長い名前と Vim の短い名前（`ic` `scs`）。
constexpr std::array<std::string_view, 2> ignorecase_names{"ignorecase", "ic"};
constexpr std::array<std::string_view, 2> smartcase_names{"smartcase", "scs"};

// `set ic` `set noic` `set ic?` と `scs` の同じ 3 つ（長い名前も・#1041）。保存する設定に載せ、
// 文言は `set wrap` と同じ `ignorecase=on` の形。問いは今の値を文言にするだけで settings は空。
[[nodiscard]] std::optional<ExResult> case_option(std::string_view option,
                                                  const EditorSettings &settings)
{
    const auto ignorecase = switch_request(option, ignorecase_names);
    const auto smartcase = switch_request(option, smartcase_names);
    if (!ignorecase.has_value() && !smartcase.has_value())
    {
        return std::nullopt;
    }
    const bool ignoring = ignorecase.has_value();
    const std::optional<bool> wanted = ignoring ? ignorecase.value() : smartcase.value();
    const std::string_view name = ignoring ? ignorecase_names.front() : smartcase_names.front();
    if (!wanted.has_value())
    {
        const bool current = ignoring ? settings.ignorecase : settings.smartcase;
        return ExResult{std::nullopt, std::nullopt, std::nullopt, switch_message(name, current)};
    }
    EditorSettings changed = settings;
    if (ignoring)
    {
        changed.ignorecase = wanted.value();
    }
    else
    {
        changed.smartcase = wanted.value();
    }
    return ExResult{std::move(changed), std::nullopt, std::nullopt,
                    switch_message(name, wanted.value())};
}

// 行番号の相対表示の名前（#1041）。`set rnu` `set nornu` `set rnu?` と長い名前。文言は
// `relativenumber=on` の形。
constexpr std::array<std::string_view, 2> relativenumber_names{"relativenumber", "rnu"};

[[nodiscard]] std::optional<ExResult> relativenumber_option(std::string_view option,
                                                            const EditorSettings &settings)
{
    const auto request = switch_request(option, relativenumber_names);
    if (!request.has_value())
    {
        return std::nullopt;
    }
    const std::string_view name = relativenumber_names.front();
    if (!request.value().has_value())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(name, settings.relativenumber)};
    }
    const bool wanted = request.value().value();
    EditorSettings changed = settings;
    changed.relativenumber = wanted;
    return ExResult{std::move(changed), std::nullopt, std::nullopt, switch_message(name, wanted)};
}

// INSERT の字下げの写しの名前（#1086）。`set ai` `set noai` `set ai?` と長い名前。文言は
// `autoindent=on` の形。保存する設定に載せる（relativenumber と同じ束）。
constexpr std::array<std::string_view, 2> autoindent_names{"autoindent", "ai"};

[[nodiscard]] std::optional<ExResult> autoindent_option(std::string_view option,
                                                        const EditorSettings &settings)
{
    const auto request = switch_request(option, autoindent_names);
    if (!request.has_value())
    {
        return std::nullopt;
    }
    const std::string_view name = autoindent_names.front();
    if (!request.value().has_value())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(name, settings.autoindent)};
    }
    const bool wanted = request.value().value();
    EditorSettings changed = settings;
    changed.autoindent = wanted;
    return ExResult{std::move(changed), std::nullopt, std::nullopt, switch_message(name, wanted)};
}

// 探して見る面のプレビュー欄の置き方（ADR 0189 の決定 1・3）。`set finderpreview=<値>`（値は
// auto right below off）・`set finderpreview?`・`set finderpreview`（文字列の option の名前だけは
// 問い・Vim と同じ）。短い名前 `fpv` は canonical_option が長い名前に直す。文言は
// `finderpreview=auto` の形。保存する設定に載せる（autoindent と同じ束）。表に無い値は E474 と
// 同じ失敗。
constexpr std::string_view finder_preview_option_name = "finderpreview";

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
finder_preview_option(std::string_view option, const EditorSettings &settings)
{
    return detail::chosen_option<&EditorSettings::finder_preview, finder_preview_named,
                                 finder_preview_name>(option, finder_preview_option_name, settings);
}

// 追従の余白の名前（#1041）。`set so=N` `set so?` `set so`（数の option の名前だけは問い・
// Vim と同じ）と長い名前。値は core の scrolloff_of の 1 本で読み、範囲の外は E474 と同じ失敗。
constexpr std::array<std::string_view, 2> scrolloff_names{"scrolloff", "so"};

[[nodiscard]] DisplayText scrolloff_message(std::size_t value)
{
    return DisplayText::parse(std::string(scrolloff_names.front()) + "=" + std::to_string(value))
        .value();
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
scrolloff_result(std::string_view value, const EditorSettings &settings)
{
    const auto parsed = scrolloff_of(value);
    if (!parsed.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    EditorSettings changed = settings;
    changed.scrolloff = parsed.value();
    return ExResult{std::move(changed), std::nullopt, std::nullopt,
                    scrolloff_message(parsed.value())};
}

[[nodiscard]] bool asks_for(std::string_view option, std::string_view name) noexcept
{
    return option == name || (option.ends_with('?') && option.substr(0, option.size() - 1) == name);
}

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
scrolloff_option(std::string_view option, const EditorSettings &settings)
{
    for (const std::string_view name : scrolloff_names)
    {
        if (asks_for(option, name))
        {
            return ExResult{std::nullopt, std::nullopt, std::nullopt,
                            scrolloff_message(settings.scrolloff)};
        }
        if (option.starts_with(name) && option.substr(name.size()).starts_with('='))
        {
            return scrolloff_result(option.substr(name.size() + 1), settings);
        }
    }
    return std::nullopt;
}

// キャレットの動き（ADR 0192 の決定 1・#1933）。`set caretmotion` `set nocaretmotion` `set
// caretmotion?` と、時間の `set caretmotiontime=N` `set caretmotiontime?` `set caretmotiontime`（数
// の option の名前だけは問い・scrolloff と同じ）。Vim に無い名前なので短い名前は無い。時間は core
// の caret_motion_time_of の 1 本で読み、範囲（40〜300）の外は E474 と同じ失敗。打ったときの粒（ADR
// 0192 の追補・#1979）も同じ形の `set caretsparks` `set nocaretsparks` `set caretsparks?`（短い名前
// は無い）。
constexpr std::array<std::string_view, 1> caret_motion_names{"caretmotion"};
constexpr std::array<std::string_view, 1> caret_sparks_names{"caretsparks"};
constexpr std::string_view caret_motion_time_name = "caretmotiontime";

// キャレットの動きと粒の切り替え（names の 1 つの名前・member は設定の真偽の欄）。
[[nodiscard]] std::optional<ExResult>
caret_switch_option(std::string_view option, const EditorSettings &settings,
                    const std::array<std::string_view, 1> &names, bool EditorSettings::*member)
{
    const auto request = switch_request(option, names);
    if (!request.has_value())
    {
        return std::nullopt;
    }
    const std::string_view name = names.front();
    if (!request.value().has_value())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(name, settings.*member)};
    }
    const bool wanted = request.value().value();
    EditorSettings changed = settings;
    changed.*member = wanted;
    return ExResult{std::move(changed), std::nullopt, std::nullopt, switch_message(name, wanted)};
}

[[nodiscard]] std::optional<ExResult> caret_motion_option(std::string_view option,
                                                          const EditorSettings &settings)
{
    auto motion =
        caret_switch_option(option, settings, caret_motion_names, &EditorSettings::caret_motion);
    if (motion.has_value())
    {
        return motion;
    }
    return caret_switch_option(option, settings, caret_sparks_names, &EditorSettings::caret_sparks);
}

[[nodiscard]] DisplayText caret_motion_time_message(std::uint16_t value)
{
    return DisplayText::parse(std::string(caret_motion_time_name) + "=" + std::to_string(value))
        .value();
}

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
caret_motion_time_option(std::string_view option, const EditorSettings &settings)
{
    if (asks_for(option, caret_motion_time_name))
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        caret_motion_time_message(settings.caret_motion_time)};
    }
    if (!option.starts_with(caret_motion_time_name) ||
        !option.substr(caret_motion_time_name.size()).starts_with('='))
    {
        return std::nullopt;
    }
    const auto parsed = caret_motion_time_of(option.substr(caret_motion_time_name.size() + 1));
    if (!parsed.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    EditorSettings changed = settings;
    changed.caret_motion_time = parsed.value();
    return ExResult{std::move(changed), std::nullopt, std::nullopt,
                    caret_motion_time_message(parsed.value())};
}

// 枠の「広げる / 狭める」の 1 回分（ADR 0148 の 2026-11-23 の追補・#1972）。`set paneresizestep=N`
// `set paneresizestep?` `set paneresizestep`（数の option の名前だけは問い）と、Vim の回数なしの
// `Ctrl-w > < + -` が従うかの `set paneresizestepvim` `set nopaneresizestepvim`
// `set paneresizestepvim?`。Vim に無い名前なので短い名前は無い。升の数は core の
// pane_resize_step_of の 1 本で読み、範囲（1〜40）の外は E474 と同じ失敗。
constexpr std::array<std::string_view, 1> pane_resize_step_vim_names{"paneresizestepvim"};
constexpr std::string_view pane_resize_step_name = "paneresizestep";

[[nodiscard]] std::optional<ExResult> pane_resize_step_vim_option(std::string_view option,
                                                                  const EditorSettings &settings)
{
    const auto request = switch_request(option, pane_resize_step_vim_names);
    if (!request.has_value())
    {
        return std::nullopt;
    }
    const std::string_view name = pane_resize_step_vim_names.front();
    if (!request.value().has_value())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(name, settings.pane_resize_step_vim)};
    }
    const bool wanted = request.value().value();
    EditorSettings changed = settings;
    changed.pane_resize_step_vim = wanted;
    return ExResult{std::move(changed), std::nullopt, std::nullopt, switch_message(name, wanted)};
}

[[nodiscard]] DisplayText pane_resize_step_message(std::uint8_t value)
{
    return DisplayText::parse(std::string(pane_resize_step_name) + "=" + std::to_string(value))
        .value();
}

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
pane_resize_step_option(std::string_view option, const EditorSettings &settings)
{
    if (asks_for(option, pane_resize_step_name))
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        pane_resize_step_message(settings.pane_resize_step)};
    }
    if (!option.starts_with(pane_resize_step_name) ||
        !option.substr(pane_resize_step_name.size()).starts_with('='))
    {
        return std::nullopt;
    }
    const auto parsed = pane_resize_step_of(option.substr(pane_resize_step_name.size() + 1));
    if (!parsed.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    EditorSettings changed = settings;
    changed.pane_resize_step = parsed.value();
    return ExResult{std::move(changed), std::nullopt, std::nullopt,
                    pane_resize_step_message(parsed.value())};
}

// 枠の大きさの 2 つ（#1972）。どれにも当たらなければ無し。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
pane_resize_options(std::string_view option, const EditorSettings &settings)
{
    auto follows = pane_resize_step_vim_option(option, settings);
    if (follows.has_value())
    {
        return std::expected<ExResult, ExEvaluationFailure>{std::move(follows).value()};
    }
    return pane_resize_step_option(option, settings);
}

// 画面の見え方の option（行番号の相対表示と追従の余白・#1041、ミニマップ・ADR 0171）と、同じ束で
// 保存する INSERT の字下げの写し（#1086）とキャレットの動き（ADR
// 0192）。どれにも当たらなければ無し。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
view_option(std::string_view option, const EditorSettings &settings)
{
    auto relative = relativenumber_option(option, settings);
    if (relative.has_value())
    {
        return std::expected<ExResult, ExEvaluationFailure>{std::move(relative).value()};
    }
    auto listed = listed_feature_option(option, settings);
    if (listed.has_value())
    {
        return std::expected<ExResult, ExEvaluationFailure>{std::move(listed).value()};
    }
    auto guides = indent_guide_option(option, settings);
    if (guides.has_value())
    {
        return std::move(guides).value();
    }
    auto invisibles = list_option(option, settings);
    if (invisibles.has_value())
    {
        return std::move(invisibles).value();
    }
    auto indent = autoindent_option(option, settings);
    if (indent.has_value())
    {
        return std::expected<ExResult, ExEvaluationFailure>{std::move(indent).value()};
    }
    auto preview = finder_preview_option(option, settings);
    if (preview.has_value())
    {
        return std::move(preview).value();
    }
    auto motion = caret_motion_option(option, settings);
    if (motion.has_value())
    {
        return std::expected<ExResult, ExEvaluationFailure>{std::move(motion).value()};
    }
    auto timing = caret_motion_time_option(option, settings);
    if (timing.has_value())
    {
        return std::move(timing).value();
    }
    auto resizing = pane_resize_options(option, settings);
    if (resizing.has_value())
    {
        return std::move(resizing).value();
    }
    return scrolloff_option(option, settings);
}

// Vim が値を置いた後に窓の先頭を決め直す option の名前（ADR 0019 の #1524 の追補）。Nib が
// `:set` で受ける option のうち、Vim 9.1（v9.1.0004 の optiondefs.h）で `P_RWIN`（`wrap`
// `relativenumber`）か `P_RALL`（`hlsearch` `scrolloff`）を持つものだけ。`check_redraw` が
// `changed_window_setting` を呼ぶ旗はこの 2 つと `P_RBUF` で、Nib の受ける option に `P_RBUF` は
// 無い。ほかの option（`ignorecase` `smartcase` `incsearch` `clipboard` `filetype` `fileformat`、
// 端末の Vim では `check_redraw` を通らない `guifont`）と Vim に無い Nib だけの option は載せない
// （Vim 9.1 の実測・`D:/NeNeNib/scripts/20261112/1524/probe.py`）。option ごとに分岐を書かない。
constexpr std::array<std::string_view, 6> window_setting_names{"wrap",     "relativenumber", "rnu",
                                                               "hlsearch", "scrolloff",      "so"};

// `name` `no<name>` `<name>=<値>` のどれか（問いの `?` と値の無い数の名前は呼び手が除く）。
[[nodiscard]] bool names_window_setting(std::string_view option) noexcept
{
    const std::string_view name = option.substr(0, option.find('='));
    return std::ranges::any_of(
        window_setting_names, [name](std::string_view row)
        { return name == row || (name.starts_with("no") && name.substr(2) == row); });
}

// 値を置いた `:set` だけが決め直す。問い（`set rnu?` `set so`）は設定も強調も変えない答えなので、
// 値を置いたかは答えの欄で見る（同じ値を置き直す `set nornu` も設定を載せるので真）。
[[nodiscard]] ExResult with_window_recheck(ExResult result, std::string_view option)
{
    result.rechecks_window = (result.settings.has_value() || result.highlight.has_value()) &&
                             names_window_setting(option);
    return result;
}

// 真偽の option の今の値を読む関数（設定の正本の欄か、設定に載せない Vim の状態から）。
using SwitchReader = bool (*)(const EditorSettings &, const ExWindowState &) noexcept;
// 表の 1 行: 長い名前・Vim の短い名前（無ければ空）・今の値・Nib が値を変えられるか。変えられない
// 行（Nib の振る舞いが固定の option・#1561）は今の値と同じ値を置く形だけを受けて何もしない。
using SwitchOption = std::tuple<std::string_view, std::string_view, SwitchReader, bool>;

// `:set` の真偽の option（長い名前と Vim の短い名前・#1525）。`{name}!` `no{name}!` `inv{name}` の
// 反転と `{name}&` の既定値はこの表の 1 か所から引く（名前と値を同じ行に置く・レビュー L3）。
// hlsearch と incsearch の値は設定に無い Vim の状態（ExWindowState）から読む（レビュー L4）。
// wrapscan は保存しない窓の記憶、字下げの expandtab・shiftround（#2088・ADR
// 0196）は設定（settings.v8） に保存する。magic は Nib の 振る舞いが固定（照合器は
// magic）なので、変えられない行（#1561）。
constexpr std::array<SwitchOption, 40> switch_options{{
    {"wrap", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.wrapping == LineWrapping::wrap; }, true},
    {"guide", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.guide == GuideVisibility::shown; }, true},
    {"ignorecase", "ic", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.ignorecase; }, true},
    {"smartcase", "scs", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.smartcase; }, true},
    {"relativenumber", "rnu", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.relativenumber; }, true},
    {"autoindent", "ai", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.autoindent; }, true},
    {"caretmotion", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.caret_motion; }, true},
    {"caretsparks", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.caret_sparks; }, true},
    {"paneresizestepvim", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.pane_resize_step_vim; }, true},
    {minimap_feature, "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return minimap_shown(settings); }, true},
    {feature_cost(EditorFeature::indent_guides).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::indent_guides); }, true},
    {indent_guide_highlight_current_option_name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.indent_guide_highlight_current; }, true},
    {"explorer", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.explorer; }, true},
    {"lsp", "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.lsp; }, true},
    // `:noh` の後（suspended）も 'hlsearch' は立っている（Vim の no_hlsearch は別の旗）。
    {"hlsearch", "hls", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.highlight != VimSearchHighlight::off; }, true},
    {"incsearch", "is", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.incsearch; }, true},
    {"wrapscan", "ws", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.wrapscan; }, true},
    {"magic", "", [](const EditorSettings &, const ExWindowState &) noexcept { return true; },
     false},
    {"expandtab", "et", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.indent.expand_tab; }, true},
    // 不可視文字の全体と種類・括弧の色分け（ADR 0193 の決定 3・4・#1977・#2093）。
    {feature_cost(EditorFeature::list).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::list); }, true},
    {list_eol_option_name, "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.list_eol; }, true},
    {list_tab_option_name, "", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.list_tab; }, true},
    {list_wide_space_option_name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.list_wide_space; }, true},
    {feature_cost(EditorFeature::bracket_colors).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::bracket_colors); }, true},
    // ゴーストテキスト（ADR 0200 の決定 8・#2137）。
    {feature_cost(EditorFeature::ghost_text).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::ghost_text); }, true},
    // 起動画面を放置したときの遊びの演出（ADR 0203 の決定 7.1・#2205）。
    {feature_cost(EditorFeature::idle_play).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::idle_play); }, true},
    {feature_cost(EditorFeature::idle_play_ink).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::idle_play_ink); }, true},
    {feature_cost(EditorFeature::idle_play_pen).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::idle_play_pen); }, true},
    {feature_cost(EditorFeature::idle_play_unravel).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::idle_play_unravel); }, true},
    // 選んだ文字のドラッグ（#2186 の段 1）。
    {feature_cost(EditorFeature::drag_drop).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::drag_drop); }, true},
    // 補完のスニペットの穴埋め（#2258）。
    {feature_cost(EditorFeature::snippets).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::snippets); }, true},
    // 名前の打ち始めで開く面（ADR 0200 の決定 8・段 2・#2257）。
    {feature_cost(EditorFeature::quick_suggest).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::quick_suggest); }, true},
    {feature_cost(EditorFeature::quick_suggest_vim).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::quick_suggest_vim); }, true},
    // 自分で登録するスニペットの prefix ＋ Tab（#2264）。
    {feature_cost(EditorFeature::snippet_tab).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::snippet_tab); }, true},
    {feature_cost(EditorFeature::snippet_tab_vim).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::snippet_tab_vim); }, true},
    // 補完の確定の自動の import（#2266）。
    {feature_cost(EditorFeature::auto_import).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::auto_import); }, true},
    // 外で変わったファイルの読み直し（Vim の 'autoread'・短い名前も Vim と同じ `ar`・ADR 0202 の
    // 決定 8・#2327）。
    {feature_cost(EditorFeature::autoread).name, "ar",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::autoread); }, true},
    {"shiftround", "sr", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.indent.shift_round; }, true},
    // 'smartindent'（#2194 の段 1・settings.v8 に保存する）。
    {"smartindent", "si", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.indent.smart_indent; }, true},
    // 窓の位置と大きさを覚えるか（ADR 0199 の決定 10・Vim に無い Nib だけの option）。
    {"restorewindow", "rsw", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.restore_window; }, true},
}};

// 表の真偽の option の行。表に無ければ空。
[[nodiscard]] std::optional<SwitchOption> switch_named(std::string_view name) noexcept
{
    for (const auto &option : switch_options)
    {
        const auto &[long_name, short_name, reader, settable] = option;
        if (name == long_name || (!short_name.empty() && name == short_name))
        {
            return option;
        }
    }
    return std::nullopt;
}

// 表の行の長い名前の `name` か `noname`（今の読みの形）。
[[nodiscard]] std::string switch_text(const SwitchOption &option, bool on)
{
    const std::string name(std::get<0>(option));
    return on ? name : "no" + name;
}

// 表の行の今の値。
[[nodiscard]] bool switch_value(const SwitchOption &option, const EditorSettings &settings,
                                const ExWindowState &window) noexcept
{
    return std::get<2>(option)(settings, window);
}

// `{name}!` `no{name}!` `inv{name}` を `name` か `noname` へ（Vim 9.1 の実測: 真偽の option は
// 反転する。数の option の `!` は E488、`inv` は E474、`invno{name}` は E518 で、どれも表に当たら
// ないので後の読みが unknown_option で断る）。
[[nodiscard]] std::optional<std::string>
toggled_text(std::string_view option, const EditorSettings &settings, const ExWindowState &window)
{
    std::string_view name;
    if (option.ends_with('!'))
    {
        name = option.substr(0, option.size() - 1);
        if (!switch_named(name).has_value() && name.starts_with("no"))
        {
            name.remove_prefix(2);
        }
    }
    else if (option.starts_with("inv"))
    {
        name = option.substr(3);
    }
    const auto found = switch_named(name);
    if (!found.has_value())
    {
        return std::nullopt;
    }
    return switch_text(found.value(), !switch_value(found.value(), settings, window));
}

// 数の option の今の値を読む関数（設定の正本の欄か、設定に載せない窓の記憶から・#1561・#2088）。
using NumberReader = std::size_t (*)(const EditorSettings &, const ExWindowState &) noexcept;
// 表の 1 行: 長い名前・Vim の短い名前・今の値・Nib が値を変えられるか。変えられない行は今の値と
// 同じ値を置く形だけを受けて何もしない（真偽の表と同じ・#1561）。
using NumberOption = std::tuple<std::string_view, std::string_view, NumberReader, bool>;

// `:set` の数の option（#1561）。scrolloff と shiftwidth は設定（shiftwidth は settings.v8・ADR
// 0196）、 tabstop は固定の値（ADR 0045）。`=` `:` `+=` `-=` `^=` `&` `<` と問いはこの表から引く。
constexpr std::array<NumberOption, 5> number_options{{
    {"scrolloff", "so", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.scrolloff; }, true},
    {"shiftwidth", "sw", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.indent.shift_width; }, true},
    {"tabstop", "ts",
     [](const EditorSettings &, const ExWindowState &) noexcept { return vim_tab_stop; }, false},
    {indent_guide_color_count_option_name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return std::size_t{settings.indent_guide_color_count}; }, true},
    {indent_guide_width_option_name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return std::size_t{settings.indent_guide_width}; }, true},
}};

// 表の数の option の今の値。
[[nodiscard]] std::size_t number_value_of(const NumberOption &option,
                                          const EditorSettings &settings,
                                          const ExWindowState &window) noexcept
{
    return std::get<2>(option)(settings, window);
}

// 表の数の option の行。表に無ければ空。
[[nodiscard]] std::optional<NumberOption> number_named(std::string_view name) noexcept
{
    for (const auto &option : number_options)
    {
        const auto &[long_name, short_name, reader, settable] = option;
        if (name == long_name || (!short_name.empty() && name == short_name))
        {
            return option;
        }
    }
    return std::nullopt;
}

// 表の数の option の `name=<今の値>`（長い名前）。
[[nodiscard]] std::string number_text(const NumberOption &option, std::size_t value)
{
    return std::string(std::get<0>(option)) + "=" + std::to_string(value);
}

// 既定値へ戻す接尾辞（Vim 9.1 の実測: `&` `&vim` `&vi` はどれも既定値へ戻す）。
constexpr std::array<std::string_view, 3> default_suffixes{"&vim", "&vi", "&"};

// 既定値へ戻す名前。真偽の `no{name}&` も `{name}` の既定値へ戻す（Vim 9.1 の実測・#1561。数の
// `no{name}&` は E474 のまま）。
[[nodiscard]] std::string_view reset_name(std::string_view name) noexcept
{
    if (!switch_named(name).has_value() && name.starts_with("no") &&
        switch_named(name.substr(2)).has_value())
    {
        return name.substr(2);
    }
    return name;
}

// 名前の表から選ぶ文字列の option（`finderpreview` `indentguidestyle`
// `listspace`）の既定値の書き方。 どれでもなければ値なし。
[[nodiscard]] std::optional<std::string> chosen_default_text(std::string_view name,
                                                             const EditorSettings &defaults)
{
    if (name == finder_preview_option_name)
    {
        return std::string(finder_preview_option_name) + "=" +
               std::string(finder_preview_name(defaults.finder_preview));
    }
    if (name == indent_guide_style_option_name)
    {
        return std::string(indent_guide_style_option_name) + "=" +
               std::string(indent_guide_style_name(defaults.indent_guide_style));
    }
    if (name == list_space_option_name)
    {
        return std::string(list_space_option_name) + "=" +
               std::string(list_space_name(defaults.list_space));
    }
    return std::nullopt;
}

// `{name}&`（`&vim` `&vi`）を既定値の書き方へ（#1525）。既定値は保存する設定の正本
// default_editor_settings と、Vim の状態の既定（ExWindowState の初期値・クリップボード）。文書の
// 値（filetype・fileencoding・fileformat・display）は受けない（後の読みが unknown_option で断る）。
// `language&` は既定の system へ（ADR 0123 の追補 2026-11-13 の決定 8・controller が OS を 1
// 回観測する）。
[[nodiscard]] std::optional<std::string> reset_text(std::string_view option)
{
    const auto suffix = std::ranges::find_if(default_suffixes, [option](std::string_view value)
                                             { return option.ends_with(value); });
    if (suffix == default_suffixes.end())
    {
        return std::nullopt;
    }
    const std::string_view name = reset_name(option.substr(0, option.size() - suffix->size()));
    const EditorSettings defaults = default_editor_settings();
    const auto switched = switch_named(name);
    if (switched.has_value())
    {
        return switch_text(switched.value(), switch_value(switched.value(), defaults,
                                                          ExWindowState{Appearance::dark}));
    }
    const auto number = number_named(name);
    if (number.has_value())
    {
        return number_text(number.value(), number_value_of(number.value(), defaults,
                                                           ExWindowState{Appearance::dark}));
    }
    if (name == "clipboard")
    {
        return std::string("clipboard=");
    }
    if (name == "root" && !defaults.root.has_value())
    {
        return std::string("root=");
    }
    if (name == "fontsize")
    {
        return "fontsize=" + font_size_text(defaults.font_size);
    }
    if (name == "language")
    {
        return "language=" + std::string(display_language_choice_name(defaults.ui_language));
    }
    if (const auto chosen = chosen_default_text(name, defaults))
    {
        return chosen;
    }
    if (name == "guifont")
    {
        return "guifont=" + std::string(defaults.font_family.text()) + ":h" +
               font_size_text(defaults.font_size);
    }
    return std::nullopt;
}

// 保存する設定のうち、置いて答えるのが controller の option（`lsp`・`language`）。どれにも当たら
// なければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
answered_option(std::string_view option)
{
    auto lsp = lsp_option(option);
    if (lsp.has_value())
    {
        return std::move(lsp).value();
    }
    return display_language_option(option);
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
read_set_option(std::string_view option, const EditorSettings &settings,
                const ExWindowState &window)
{
    auto view = view_option(option, settings);
    if (view.has_value())
    {
        return std::move(view).value();
    }
    auto letter_case = case_option(option, settings);
    if (letter_case.has_value())
    {
        return std::move(letter_case).value();
    }
    if (option == "wrap")
    {
        return wrap_result(settings, LineWrapping::wrap);
    }
    if (option == "nowrap")
    {
        return wrap_result(settings, LineWrapping::no_wrap);
    }
    if (option == "guide")
    {
        return guide_result(settings, GuideVisibility::shown);
    }
    if (option == "noguide")
    {
        return guide_result(settings, GuideVisibility::hidden);
    }
    if (option.starts_with("fontsize="))
    {
        return set_font_size(option.substr(9), settings);
    }
    if (option.starts_with("guifont="))
    {
        return set_gui_font(option.substr(8), settings, window.fonts);
    }
    auto explorer = explorer_option(option, settings);
    if (explorer.has_value())
    {
        return std::move(explorer).value();
    }
    auto answered = answered_option(option);
    if (answered.has_value())
    {
        return std::move(answered).value();
    }
    return unsaved_option(option);
}

// ------------------------------------------------ `:set` の形（#1561・ADR 0022 の追補）

// 文字列の option の Vim の短い名前（真偽と数は表の列が持つ）。
constexpr std::array<std::pair<std::string_view, std::string_view>, 5> value_aliases{
    {{"clipboard", "cb"},
     {"guifont", "gfn"},
     {"finderpreview", "fpv"},
     {"whichwrap", "ww"},
     {"softtabstop", "sts"}}};

// 表のどれかの名前（長い名前か短い名前）なら長い名前。どれでもなければ空。
[[nodiscard]] std::optional<std::string_view> long_name_of(std::string_view name) noexcept
{
    const auto switched = switch_named(name);
    if (switched.has_value())
    {
        return std::get<0>(switched.value());
    }
    const auto number = number_named(name);
    if (number.has_value())
    {
        return std::get<0>(number.value());
    }
    for (const auto &[long_name, short_name] : value_aliases)
    {
        if (name == long_name || name == short_name)
        {
            return long_name;
        }
    }
    return std::nullopt;
}

// 引数を長い名前の形へ（#1561）。名前（`no` `inv` の後ろも）の短い名前を長い名前に、名前の直後の
// `:` を `=` に（Vim の do_set は `name:value` を `name=value` と同じに読む）。表に無い名前は
// そのまま（後の読みが今までどおり受けるか断る）。
[[nodiscard]] std::string canonical_option(std::string_view option)
{
    std::size_t length = 0;
    while (length < option.size() && detail::ex_option_letter(option[length]))
    {
        ++length;
    }
    const std::string_view name = option.substr(0, length);
    std::string_view suffix = option.substr(length);
    std::string text;
    if (const auto plain = long_name_of(name))
    {
        text = plain.value();
    }
    else if (const auto negated = name.starts_with("no") ? long_name_of(name.substr(2))
                                                         : std::optional<std::string_view>{})
    {
        text = "no" + std::string(negated.value());
    }
    else if (const auto inverted = name.starts_with("inv") ? long_name_of(name.substr(3))
                                                           : std::optional<std::string_view>{})
    {
        text = "inv" + std::string(inverted.value());
    }
    else
    {
        text = name;
    }
    if (suffix.starts_with(':'))
    {
        text += '=';
        suffix.remove_prefix(1);
    }
    text += suffix;
    return text;
}

// 数の option の `=` `+=` `-=` `^=` を `name=<値>` へ（#1561）。値は今の値から計算し、負と範囲の
// 外は E474 と同じ失敗（Vim の端末は E487・`-es` は負を受けるが窓のある Vim に揃える）。
// scrolloff の上限を超える値は上限に畳む（Vim は画面の半分で切り詰めるので振る舞いは同じ）。
// 数の option の値の形でなければ値なし。
[[nodiscard]] std::optional<std::expected<std::string, ExEvaluationFailure>>
number_assigned(std::string_view option, const EditorSettings &settings,
                const ExWindowState &window)
{
    const std::size_t equals = option.find('=');
    if (equals == std::string_view::npos || equals == 0)
    {
        return std::nullopt;
    }
    const char operation = option[equals - 1];
    const bool operating = operation == '+' || operation == '-' || operation == '^';
    const auto row = number_named(option.substr(0, operating ? equals - 1 : equals));
    if (!row.has_value())
    {
        return std::nullopt;
    }
    const auto value = number_value(option.substr(equals + 1));
    const auto current = static_cast<std::uint64_t>(number_value_of(row.value(), settings, window));
    const auto result = value.has_value()
                            ? operated(operating ? operation : '=', current, value.value())
                            : std::nullopt;
    if (!result.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    const bool scrolled = std::get<0>(row.value()) == scrolloff_names.front();
    return number_text(row.value(), scrolled
                                        ? std::min<std::uint64_t>(result.value(), scrolloff_limit)
                                        : result.value());
}

// `clipboard+=<値>` `clipboard^=<値>` は `clipboard=<値>`（Nib の値は「無名と OS を同期するか」の 1
// つなので、足しても前に置いても同期する・#1561）。`clipboard-=` は今の値を知らないので断る。
[[nodiscard]] std::optional<std::expected<std::string, ExEvaluationFailure>>
clipboard_assigned(std::string_view option)
{
    for (const std::string_view operation : {"+=", "^="})
    {
        const std::string head = "clipboard" + std::string(operation);
        if (option.starts_with(head) && option.size() > head.size())
        {
            return "clipboard=" + std::string(option.substr(head.size()));
        }
    }
    if (option.starts_with("clipboard+=") || option.starts_with("clipboard^=") ||
        option.starts_with("clipboard-="))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return std::nullopt;
}

// `{name}<`（局所の値を大域の値へ戻す・Vim の OPT_LOCAL）。Nib の option は値を 1 つしか持たない
// ので、今の値を置き直す形へ（#1561）。真偽と数の表に無ければ値なし。
[[nodiscard]] std::optional<std::string> local_copy_text(std::string_view option,
                                                         const EditorSettings &settings,
                                                         const ExWindowState &window)
{
    if (!option.ends_with('<'))
    {
        return std::nullopt;
    }
    const std::string_view name = option.substr(0, option.size() - 1);
    const auto switched = switch_named(name);
    if (switched.has_value())
    {
        return switch_text(switched.value(), switch_value(switched.value(), settings, window));
    }
    const auto number = number_named(name);
    if (number.has_value())
    {
        return number_text(number.value(), number_value_of(number.value(), settings, window));
    }
    return std::nullopt;
}

// `no{name}?` は `{name}?`（Vim 9.1 の実測: 真偽の option の問いは `no`
// を付けても今の値を答える）。
[[nodiscard]] std::optional<std::string> negated_question(std::string_view option)
{
    if (!option.starts_with("no") || !option.ends_with('?') ||
        !switch_named(option.substr(2, option.size() - 3)).has_value())
    {
        return std::nullopt;
    }
    return std::string(option.substr(2));
}

// 値を変える書き方を今の読みの形へ 1 段だけ写す（#1525・#1561）。写した形は `&` `!` `inv` `<`
// `+=` `-=` `^=` を持たない。写す形でなければ値なし。
[[nodiscard]] std::optional<std::expected<std::string, ExEvaluationFailure>>
rewritten_option(std::string_view option, const EditorSettings &settings,
                 const ExWindowState &window)
{
    auto assigned = number_assigned(option, settings, window);
    if (assigned.has_value())
    {
        return assigned;
    }
    if (auto soft = detail::soft_tab_rewritten(option, window); soft.has_value())
    {
        return soft;
    }
    auto clipboard = clipboard_assigned(option);
    if (clipboard.has_value())
    {
        return clipboard;
    }
    auto text = toggled_text(option, settings, window)
                    .or_else([option] { return reset_text(option); })
                    .or_else([option, &settings, &window]
                             { return local_copy_text(option, settings, window); })
                    .or_else([option] { return negated_question(option); });
    if (!text.has_value())
    {
        return std::nullopt;
    }
    return std::move(text).value();
}

// 真偽と数の表の問い（`{name}?`・数は名前だけでも問い）。文言は `set wrap` と同じ `name=on` の形。
[[nodiscard]] std::optional<ExResult>
asked_option(std::string_view option, const EditorSettings &settings, const ExWindowState &window)
{
    const bool asking = option.ends_with('?');
    const std::string_view name = asking ? option.substr(0, option.size() - 1) : option;
    const auto switched = asking ? switch_named(name) : std::nullopt;
    if (switched.has_value())
    {
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(std::get<0>(switched.value()),
                                       switch_value(switched.value(), settings, window))};
    }
    const auto number = number_named(name);
    if (!number.has_value())
    {
        return std::nullopt;
    }
    return ExResult{
        std::nullopt, std::nullopt, std::nullopt,
        DisplayText::parse(
            number_text(number.value(), number_value_of(number.value(), settings, window)))
            .value()};
}

// 値を変えられない行（magic・tabstop・#1561）の置く形。今の値と同じなら受けて
// 何もしない（文言は問いと同じ）、違えば unsupported_argument（後ろの鍵を予期しない状態で流す
// より、断って再生を打ち切るほうが安全）。表の行でなければ値なし。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
fixed_option(std::string_view option, const EditorSettings &settings, const ExWindowState &window)
{
    const bool negated = option.starts_with("no");
    const auto switched = switch_named(negated ? option.substr(2) : option);
    if (switched.has_value() && !std::get<3>(switched.value()))
    {
        const bool current = switch_value(switched.value(), settings, window);
        if (current == negated)
        {
            return std::unexpected(ExFailure::unsupported_argument);
        }
        return ExResult{std::nullopt, std::nullopt, std::nullopt,
                        switch_message(std::get<0>(switched.value()), current)};
    }
    const std::size_t equals = option.find('=');
    const auto number =
        equals == std::string_view::npos ? std::nullopt : number_named(option.substr(0, equals));
    if (!number.has_value() || std::get<3>(number.value()))
    {
        return std::nullopt;
    }
    const std::size_t current = number_value_of(number.value(), settings, window);
    if (option != number_text(number.value(), current))
    {
        return std::unexpected(ExFailure::unsupported_argument);
    }
    return ExResult{std::nullopt, std::nullopt, std::nullopt,
                    DisplayText::parse(number_text(number.value(), current)).value()};
}

// 今までの読み（read_set_option）が名前を知らなかった形（#1561）。問い・窓の記憶・変えられない行。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
unknown_fallback(std::string_view option, const EditorSettings &settings,
                 const ExWindowState &window)
{
    auto asked = asked_option(option, settings, window);
    if (asked.has_value())
    {
        return std::move(asked).value();
    }
    auto remembered = window_option(option, window);
    if (remembered.has_value())
    {
        return std::move(remembered).value();
    }
    if (auto wrapping = detail::which_wrap_option(option, window); wrapping.has_value())
    {
        return std::move(wrapping).value();
    }
    return fixed_option(option, settings, window);
}

[[nodiscard]] bool is_unknown_option(const ExEvaluationFailure &failure) noexcept
{
    const auto *ex = std::get_if<ExFailure>(&failure);
    return ex != nullptr && *ex == ExFailure::unknown_option;
}

// 1 つの引数（#1525・#1561）。短い名前を長い名前に、値を変える書き方を今の読みの形へ写してから
// 読む。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
set_option(std::string_view typed, const EditorSettings &settings, const ExWindowState &window)
{
    const std::string option = canonical_option(typed);
    auto rewritten = rewritten_option(option, settings, window);
    if (rewritten.has_value() && !rewritten.value().has_value())
    {
        return shift_width_refusal(option, window, rewritten.value().error());
    }
    // 窓の決め直し（#1524）は書き換えた後の形で見る（`so&` `hls!` `invwrap` も値を置く・Vim の
    // do_set は反転と既定値でも check_redraw を通る）。
    const std::string read = rewritten.has_value() ? std::move(rewritten).value().value() : option;
    auto result = read_set_option(read, settings, window);
    if (!result && is_unknown_option(result.error()))
    {
        auto fallback = unknown_fallback(read, settings, window);
        if (fallback.has_value())
        {
            result = std::move(fallback).value();
        }
    }
    const bool reads = reads_restore_window(option);
    return std::move(result).transform(
        [&read, reads](ExResult value)
        {
            value.reads_restore_window = reads;
            return with_window_recheck(std::move(value), read);
        });
}

// `:set` の引数を空白で区切った列（Vim の do_set・`\ ` は区切らない）。`guifont=` と `root=` は
// 空白入りの値を `\ ` 無しで受ける Nib の形（ADR 0022 の決定 4・ADR 0162 の決定 7）なので、行の
// 残り全部を 1 つの引数にする（#1561）。
// 引数が行の残り全部を値に取るか（`guifont=` `gfn=` `root=`）。
[[nodiscard]] bool takes_the_rest(std::string_view text) noexcept
{
    const auto stop = std::ranges::find_if(
        text,
        [](char letter) { return detail::ex_set_blank(letter) || letter == '=' || letter == ':'; });
    const std::string_view head = text.substr(0, static_cast<std::size_t>(stop - text.begin()));
    const auto whole = long_name_of(head);
    return (whole.has_value() && whole.value() == "guifont") || head == "root";
}

// 先頭の引数の長さ（`\ ` の空白は区切らない）。
[[nodiscard]] std::size_t argument_length(std::string_view text) noexcept
{
    std::size_t end = 0;
    while (end < text.size() &&
           (!detail::ex_set_blank(text[end]) || (end > 0 && text[end - 1] == '\\')))
    {
        ++end;
    }
    return end;
}

[[nodiscard]] std::vector<std::string_view> set_arguments(std::string_view text)
{
    std::vector<std::string_view> arguments;
    while (!text.empty())
    {
        if (takes_the_rest(text))
        {
            arguments.push_back(trimmed(text));
            break;
        }
        const std::size_t end = argument_length(text);
        arguments.push_back(text.substr(0, end));
        text = trimmed(text.substr(end));
    }
    return arguments;
}

// 複数の引数で写せる答えか（設定・検索の強調・incsearch・wrapscan・表示形式と知らせ）。命令の要求
// （言語・クリップボード・lsp など controller が今の値を知って答えるもの）を持つ答えは 1 つの
// 引数でだけ受ける（#1561）。
[[nodiscard]] bool carries_request(const ExResult &result) noexcept
{
    const bool command =
        result.tab.has_value() || result.palette.has_value() || result.document.has_value() ||
        result.window.has_value() || result.line.has_value() || result.substitute.has_value() ||
        result.print.has_value() || result.lines.has_value() || result.global.has_value();
    const bool answered = result.language.has_value() || result.syntax.has_value() ||
                          result.clipboard.has_value() || result.root.has_value() ||
                          result.lsp.has_value() || result.map.has_value();
    const bool chosen = result.format.has_value() || result.preview.has_value() ||
                        result.display_language.has_value();
    return command || answered || chosen;
}

// 引数の答えを重ねられないときの理由（受けない形の失敗か、命令の要求を持つ答え）。重ねられれば空。
[[nodiscard]] std::optional<ExEvaluationFailure>
refusal_of(const std::expected<ExResult, ExEvaluationFailure> &answer)
{
    if (!answer)
    {
        return answer.error();
    }
    if (carries_request(answer.value()))
    {
        return ExFailure::unsupported_argument;
    }
    return answer.value().stopped;
}

// 前の引数の答えに次の引数の答えを重ねる。次の引数は重ねた設定と窓の状態で読む（`:set ic ic!` は
// 置いた後の値を反転する）。
void merge_set_result(ExResult &combined, ExResult next, EditorSettings &settings,
                      ExWindowState &window)
{
    if (next.settings.has_value())
    {
        settings = next.settings.value();
        combined.settings = settings;
    }
    if (next.highlight.has_value())
    {
        combined.highlight = next.highlight;
        window.highlight = requested_highlight(window.highlight, next.highlight.value());
    }
    if (next.incsearch.has_value())
    {
        combined.incsearch = next.incsearch;
        window.incsearch = next.incsearch.value();
    }
    if (next.wrapscan.has_value())
    {
        combined.wrapscan = next.wrapscan;
        window.wrapscan = next.wrapscan.value();
    }
    if (next.indent.has_value())
    {
        combined.indent = next.indent;
        window.indent = next.indent.value();
    }
    if (next.restore_window.has_value())
    {
        combined.restore_window = next.restore_window;
        window.restore_window = next.restore_window.value();
    }
    if (next.whichwrap.has_value())
    {
        combined.whichwrap = next.whichwrap;
        window.whichwrap = next.whichwrap.value();
    }
    if (next.display.has_value())
    {
        combined.display = next.display;
    }
    combined.rechecks_window = combined.rechecks_window || next.rechecks_window;
    combined.reads_restore_window = combined.reads_restore_window || next.reads_restore_window;
}

// `:set` の 1 行（#1561）。引数が 1 つなら今までどおりの答え。複数なら左から順に読んで答えを
// 重ね、知らせは並べる。誤りの引数（受けない形・命令の要求を持つ答え）で止まり、最初の引数なら
// その失敗、2 つ目より後なら前の分の答えに止まった理由（stopped）を添える（Vim の do_set は誤りの
// 引数で止まり、前に置いた値は残す・実測）。設定は重ねた 1 つなので保存は 1 回。
// 重ねている設定と窓の状態（次の引数はこれで読む）。
using SetPlace = std::pair<EditorSettings, ExWindowState>;

// 次の引数の答えを重ねられれば重ねて知らせを並べる（止まった引数の答えでも、`sw=-1` の sw=8 の
// ように値を持つなら写す・Vim の do_set は誤りの前に値を置く）。重ねたら真。
[[nodiscard]] bool stacked(ExResult &combined, std::string &message,
                           std::expected<ExResult, ExEvaluationFailure> next, SetPlace &place)
{
    if (!next.has_value() || carries_request(next.value()))
    {
        return false;
    }
    message += (message.empty() ? "" : " ") + std::string(next.value().message.text());
    merge_set_result(combined, std::move(next).value(), place.first, place.second);
    return true;
}

[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
set_command(std::string_view argument, const EditorSettings &settings, const ExWindowState &window)
{
    const auto arguments = set_arguments(argument);
    if (arguments.size() <= 1)
    {
        return set_option(arguments.empty() ? argument : arguments.front(), settings, window);
    }
    SetPlace place{settings, window};
    // 知らせは最後に並べた文で置き換える（最初の引数を重ねられなければ断るので空にならない）。
    ExResult combined{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse("set").value()};
    std::string message;
    for (std::size_t index = 0; index < arguments.size(); ++index)
    {
        auto next = set_option(arguments[index], place.first, place.second);
        combined.stopped = refusal_of(next);
        const bool placed = stacked(combined, message, std::move(next), place);
        if (combined.stopped.has_value() && index == 0 && !placed)
        {
            return std::unexpected(combined.stopped.value());
        }
        if (combined.stopped.has_value())
        {
            break;
        }
    }
    combined.message = clipped_display_text(message).value();
    return combined;
}

// 命令の名前の省略は Vim 9.1 のとおり「最短の形から完全な形までの前方一致」の 1 つ。タブ・一覧・
// 保存と終了の表と `:nohlsearch` が同じ判定を使う（Issue #501）。
[[nodiscard]] bool abbreviates(std::string_view input, std::string_view name,
                               std::size_t shortest) noexcept
{
    return input.size() >= shortest && name.starts_with(input);
}

// `:se[t]` `:setl[ocal]` `:setg[lobal]`（#1561）。Nib の option は値を 1 つしか持たないので、局所と
// 大域の命令も `:set` と同じに読む（Vim 9.1 の実測: `:setl ic` `:setg ic` も受けて流す）。
[[nodiscard]] bool is_set_command(std::string_view name) noexcept
{
    constexpr std::size_t set_shortest = 2;
    constexpr std::size_t scoped_shortest = 4;
    return abbreviates(name, "set", set_shortest) ||
           abbreviates(name, "setlocal", scoped_shortest) ||
           abbreviates(name, "setglobal", scoped_shortest);
}

// `:noh[lsearch]`（最短は `noh`・`:no` は Vim では noremap）。
constexpr std::string_view nohlsearch_name = "nohlsearch";
constexpr std::size_t nohlsearch_shortest = 3;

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
    if (range > 0 || !trimmed(text.substr(range + letters)).empty())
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
constexpr std::string_view vertical_name = "vertical";
constexpr std::size_t vertical_shortest = 4;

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
        rest = trimmed(rest.substr(letters));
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
    const auto sizing = resize_sizing_of(trimmed(rest.substr(letters)), dimension);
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

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
print_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), hardcopy_name, hardcopy_shortest))
    {
        return std::nullopt;
    }
    if (range > 0 || !trimmed(text.substr(range + letters)).empty())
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

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
lsp_log_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (text.substr(range, letters) != lsp_log_name)
    {
        return std::nullopt;
    }
    if (range > 0 || !trimmed(text.substr(range + letters)).empty())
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

[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
version_command(std::string_view text)
{
    const std::size_t range = leading(text, is_digit);
    const std::size_t letters = leading(text.substr(range), is_letter);
    if (!abbreviates(text.substr(range, letters), version_name, version_shortest))
    {
        return std::nullopt;
    }
    if (range > 0 || !trimmed(text.substr(range + letters)).empty())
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
    const std::string_view argument = trimmed(text.substr(range + letters));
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
    const std::string_view argument = trimmed(text.substr(range + letters));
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
    const auto query = trimmed(suffix);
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
    const auto argument = trimmed(suffix);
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
        space == std::string_view::npos ? std::string_view{} : trimmed(text.substr(space + 1));
    if (!abbreviates(name, nohlsearch_name, nohlsearch_shortest) || !argument.empty())
    {
        return std::nullopt;
    }
    return highlight_result(VimSearchHighlight::suspended);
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

// `:d` `:y` と `:g` `:v`（ADR 0168 の段 3a）。range は範囲の字面（無ければ `:d` `:y` は今の行・
// `:g` は本文の全体）。どれでもなければ値なし。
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
    return result;
}

// 命令の字面が `|` を自分で読むか（`:s` の族と `:g`・区切りの間の `|` は文字。`:grep` は行の残りの
// 全部が検索語・ADR 0167 の決定 1）。
[[nodiscard]] bool takes_bar(std::string_view command)
{
    return substitute_command(command).has_value() || global_command(command).has_value() ||
           grep_command(command).has_value();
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
        space == std::string_view::npos ? std::string_view{} : trimmed(text.substr(space + 1)));
    if (name == "colorscheme")
    {
        return colorscheme(argument, settings, window.system_appearance, themes);
    }
    if (is_set_command(name))
    {
        return set_command(argument, settings, window);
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
// は数えない。
[[nodiscard]] bool percent_followed(std::string_view text) noexcept
{
    for (std::size_t at = 0; at + 1 < text.size(); ++at)
    {
        if (text[at] == '\'')
        {
            ++at;
            continue;
        }
        if (text[at] == '%' && text[at + 1] != ',' && text[at + 1] != ';')
        {
            return true;
        }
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

// Vim で範囲を取らない命令の答えか（`:set` 系・`:colorscheme`・`:noh`・`map` 系・`:syntax`）。
[[nodiscard]] bool takes_no_range(std::string_view name, const ExResult &result) noexcept
{
    return is_set_command(name) || name == "colorscheme" || result.highlight.has_value() ||
           result.map.has_value() || result.syntax.has_value() || result.delmarks.has_value() ||
           result.view.has_value() || (result.tab.has_value() && ex_tab_takes_no_range(name));
}

// 範囲つきの行（ADR 0022 の追補 #1526）。範囲が無ければ値なし。範囲だけなら range_only。
// 範囲の後ろの命令は範囲なしで評価し、失敗ならその失敗、範囲を取らない命令なら
// no_range_allowed、ほかは Nib がまだ範囲つきの形を持たないので unsupported_argument。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
ranged_command(std::string_view text, const EditorSettings &settings, const ExWindowState &window,
               const ThemeCatalog &themes)
{
    const std::size_t range = range_length(text);
    if (range == 0)
    {
        return std::nullopt;
    }
    const auto command = trimmed(text.substr(range));
    if (command.empty())
    {
        return range_only(text);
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
    const auto name = command.substr(0, command.find(' '));
    return std::unexpected(takes_no_range(name, evaluated.value())
                               ? ExFailure::no_range_allowed
                               : ExFailure::unsupported_argument);
}
// 候補は命令の完全な形だけで、省略の形を並べない（`nohlsearch` は 1 つ・Issue #501）。
// 問いの形（`set clipboard?` `set explorer?` `set root?` `set lsp?`）は並べない（`?`
// は操作の一覧の印と重なる）。
constexpr std::array<std::string_view, 89> fixed_candidates{"colorscheme",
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
    for (const auto option : language_options)
    {
        append_language_names(candidates, prefix, "set " + std::string(option) + "=");
    }
}

// `features=` の名前で持つ機能の `set <名前>` `set no<名前>`（表 feature_costs の listed
// の行から作る・ ADR 0193 の決定 3・名前の別表を書かない）。
void append_listed_feature_candidates(std::vector<std::string> &candidates,
                                      std::optional<std::string_view> prefix)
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
        if (row.storage == FeatureStorage::listed)
        {
            append("set " + std::string(row.name));
            append("set no" + std::string(row.name));
        }
    }
}

[[nodiscard]] std::vector<std::string> matching_candidates(const ThemeCatalog &themes,
                                                           std::optional<std::string_view> prefix)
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
    append_listed_feature_candidates(candidates, prefix);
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
    append_document_candidates(candidates, prefix);
    append_theme_candidates(candidates, themes, prefix);
    return candidates;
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
    text = trimmed(text);
    // `|` は命令の区切りで Nib は続けて流さない。`:s` と `:g`
    // だけは区切りの間（パターンと置き換え）の
    // `|` を 文字として読む（Vim の ex_substitute と ex_global・ADR 0168 の追補と段 3a）。フラグの
    // 後ろと `:g` の命令の `|` は命令の字面が断る。
    if (text.find('|') != std::string_view::npos && !takes_bar(text.substr(range_length(text))))
    {
        return std::unexpected(ExFailure::unknown_command);
    }
    if (auto ranged = ranged_command(text, settings, window, themes))
    {
        return std::move(ranged).value();
    }
    return unranged_command(text, settings, window, themes);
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
        space == std::string_view::npos ? std::string_view{} : trimmed(text.substr(space + 1)));
    return std::pair{text.substr(0, space), argument};
}
} // namespace

std::optional<std::vector<OffsetRange>> ex_set_argument_ranges(std::string_view text)
{
    const auto parts = unranged_parts(trimmed(text));
    if (!parts.has_value() || !is_set_command(parts.value().first))
    {
        return std::nullopt;
    }
    std::vector<OffsetRange> ranges;
    for (const std::string_view argument : set_arguments(parts.value().second))
    {
        ranges.push_back(range_within(text, argument));
    }
    return ranges;
}

std::optional<OffsetRange> ex_colorscheme_argument_range(std::string_view text)
{
    const auto parts = unranged_parts(trimmed(text));
    if (!parts.has_value() || parts.value().first != "colorscheme")
    {
        return std::nullopt;
    }
    return range_within(text, parts.value().second);
}

std::vector<std::string> ex_command_candidates(const ThemeCatalog &themes)
{
    return matching_candidates(themes, std::nullopt);
}

std::vector<std::string> command_completions(std::string_view prefix, const ThemeCatalog &themes,
                                             const FontFamilies &fonts)
{
    auto candidates = matching_candidates(themes, prefix);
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
        return DisplayText::parse(
                   "Use set fontsize=, set guifont=, set (no)hlsearch or set (no)guide")
            .value();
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
    }
    std::unreachable();
}
} // namespace nenenib::core
