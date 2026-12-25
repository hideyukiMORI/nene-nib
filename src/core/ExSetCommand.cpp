#include "ExSetCommand.hpp"
#include "ExArgumentRanges.hpp"
#include "ExSetText.hpp"
#include "ExTableOption.hpp"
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
using detail::ex_read_indent;
using detail::ex_trimmed;
using detail::indent_guide_color_count_option_name;
using detail::indent_guide_highlight_current_option_name;
using detail::indent_guide_option;
using detail::indent_guide_style_option_name;
using detail::indent_guide_width_option_name;
using detail::indent_width_refusal;
using detail::list_eol_option_name;
using detail::list_option;
using detail::list_space_option_name;
using detail::list_tab_option_name;
using detail::list_wide_space_option_name;
using detail::listed_feature_option;
using detail::number_value;
using detail::operated;
using detail::reads_restore_window;
using detail::switch_message;
using detail::switch_request;
using detail::window_option;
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
    const auto name = ex_trimmed(value);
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
    const auto family = DisplayText::parse(ex_trimmed(value.substr(0, separator)));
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

// 文書の値の問いの答え（#2355）。値は評価に渡された今の文書の値（ExWindowState.document）で、要求を
// 持たないので、ほかの引数と 1 行に並べて重ねられる（`:set ff list`）。
[[nodiscard]] ExResult document_answer(const std::string &message)
{
    return ExResult{std::nullopt, std::nullopt, std::nullopt, DisplayText::parse(message).value()};
}

// 言語は文書ごとの値で設定に載せないので settings は空のまま返す（ADR 0154 の決定 1・4）。
[[nodiscard]] ExResult language_result(Language language)
{
    return ExResult{
        .settings = std::nullopt,
        .highlight = std::nullopt,
        .incsearch = std::nullopt,
        .message = DisplayText::parse("filetype=" + std::string(language_name(language))).value(),
        .language = ExLanguageRequest{language}};
}

// `filetype=<名前>` `ft=<名前>` と `filetype?` `ft?`。名前が言語の表に無ければ E474（Vim は任意の
// 文字列を受けるが、Nib の言語は閉じている・決定 4 と 8）。言語の option でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
language_option(std::string_view option, const ExDocumentValues &document)
{
    for (const auto name : detail::ex_language_options)
    {
        if (!option.starts_with(name))
        {
            continue;
        }
        const auto rest = option.substr(name.size());
        if (rest == "?")
        {
            return document_answer("filetype=" + std::string(language_name(document.language)));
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
        return language_result(language.value());
    }
    return std::nullopt;
}

// 保存の形の option の名前（ADR 0010 の追補 #1049 の決定 2 の (b)）。完全な形と Vim の短い形。
constexpr std::array<std::string_view, 2> encoding_options{"fileencoding", "fenc"};
constexpr std::array<std::string_view, 2> line_ending_options{"fileformat", "ff"};

// 保存の形は文書の値で設定に載せない。欄の名前（完全な形）。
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

[[nodiscard]] ExResult format_result(DocumentFormatKind kind, DocumentFormat chosen)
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

// 問いの答えの今の値の Vim の名前（#2355）。
[[nodiscard]] std::string_view format_value_name(DocumentFormatKind kind,
                                                 const ExDocumentValues &document) noexcept
{
    switch (kind)
    {
    case DocumentFormatKind::encoding:
        return encoding_option_name(document.encoding);
    case DocumentFormatKind::line_ending:
        return line_ending_option_name(document.line_ending);
    }
    std::unreachable();
}

// `name=<値>` と `name?`。値が表に無ければ E474（Vim は任意の文字コードを受けるが、Nib の文字コード
// は閉じている）。欄の名前でなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
format_option_of(std::string_view option, DocumentFormatKind kind,
                 std::span<const std::string_view> names, const ExDocumentValues &document)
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
            return document_answer(std::string(format_option_name(kind)) + "=" +
                                   std::string(format_value_name(kind, document)));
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
        return format_result(kind, chosen.value());
    }
    return std::nullopt;
}

// 文書の値の option（言語・保存の形）。どれにも当たらなければ空。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
document_option(std::string_view option, const ExDocumentValues &document)
{
    // 表示形式の問いも今の文書の値から答える（#2355）。答えの文は選ぶ形と同じ display_result の文。
    if (option == "display?")
    {
        return document_answer(std::string(display_result(document.display).message.text()));
    }
    auto language = language_option(option, document);
    if (language.has_value())
    {
        return language;
    }
    auto encoding =
        format_option_of(option, DocumentFormatKind::encoding, encoding_options, document);
    if (encoding.has_value())
    {
        return encoding;
    }
    return format_option_of(option, DocumentFormatKind::line_ending, line_ending_options, document);
}

// 設定に載せない名前の option（検索の強調・incsearch・表示形式・言語・クリップボード）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
unsaved_option(std::string_view option, const ExDocumentValues &document)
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
    auto value = document_option(option, document);
    if (value.has_value())
    {
        return std::move(value).value();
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
constexpr std::array<std::string_view, 7> window_setting_names{
    "wrap", "relativenumber", "rnu", "hlsearch", "scrolloff", "so", detail::tab_stop_option_name};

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
    result.rechecks_window = (result.settings.has_value() || result.highlight.has_value() ||
                              result.indent.has_value() || result.local_indent.has_value()) &&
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
constexpr std::array<SwitchOption, 54> switch_options{{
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
    // 'joinspaces'（#2367・D178）。wrapscan と同じく保存しない窓の記憶。
    {"joinspaces", "js", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return window.joinspaces; }, true},
    {"magic", "", [](const EditorSettings &, const ExWindowState &) noexcept { return true; },
     false},
    {"expandtab", "et", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return ex_read_indent(window).expand_tab; }, true},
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
    // 'showcmd'（#2356・D159）。Vim の短い名前 `sc` も受け、`features=showcmd` に保存する。
    {feature_cost(EditorFeature::show_command).name, "sc",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::show_command); }, true},
    // Emmet の鍵（#2366・ADR 0201 の 2026-12-18 の追補）。
    {feature_cost(EditorFeature::emmet).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet); }, true},
    {feature_cost(EditorFeature::emmet_tab).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_tab); }, true},
    {feature_cost(EditorFeature::emmet_markdown).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_markdown); }, true},
    {feature_cost(EditorFeature::emmet_strict).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_strict); }, true},
    {feature_cost(EditorFeature::emmet_first).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_first); }, true},
    // 閉じタグの自動挿入（#2419・ADR 0209 の決定 7）。
    {feature_cost(EditorFeature::close_tag).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::close_tag); }, true},
    // Emmet の鍵で広げる文書（#2321 の段 2f・D177 の (3)）。
    {feature_cost(EditorFeature::emmet_jsx).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_jsx); }, true},
    {feature_cost(EditorFeature::emmet_vue).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_vue); }, true},
    {feature_cost(EditorFeature::emmet_svelte).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::emmet_svelte); }, true},
    // タイプライターの音（ADR 0211）。
    {feature_cost(EditorFeature::typewriter).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::typewriter); }, true},
    {feature_cost(EditorFeature::typewriter_office).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::typewriter_office); }, true},
    {feature_cost(EditorFeature::typewriter_electric).name, "",
     [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return feature_enabled(settings, EditorFeature::typewriter_electric); }, true},
    {"shiftround", "sr", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return ex_read_indent(window).shift_round; }, true},
    // 'smartindent'（#2194 の段 1・settings.v8 に保存する）。
    {"smartindent", "si", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return ex_read_indent(window).smart_indent; }, true},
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

// `:set` の数の option（#1561）。scrolloff・shiftwidth（settings.v8・ADR 0196）・tabstop
// （settings.v9・#2463）は設定。`=` `:` `+=` `-=` `^=` `&` `<` と問いはこの表から引く。
constexpr std::array<NumberOption, 5> number_options{{
    {"scrolloff", "so", [](const EditorSettings &settings, const ExWindowState &) noexcept
     { return settings.scrolloff; }, true},
    {"shiftwidth", "sw", [](const EditorSettings &, const ExWindowState &window) noexcept
     { return ex_read_indent(window).shift_width; }, true},
    {detail::tab_stop_option_name, "ts",
     [](const EditorSettings &, const ExWindowState &window) noexcept
     { return ex_read_indent(window).tab_stop.columns(); }, true},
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
    return unsaved_option(option, window.document);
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

// 計算した値を option に置ける値へ。tabstop は 1〜9999 の外なら値なし、scrolloff は上限に畳む。
// 計算できなかった値（値なし）は値なしのまま。
[[nodiscard]] std::optional<std::uint64_t> number_placed(const NumberOption &row,
                                                         std::optional<std::uint64_t> value)
{
    if (!value.has_value())
    {
        return std::nullopt;
    }
    if (std::get<0>(row) == scrolloff_names.front())
    {
        return std::min<std::uint64_t>(value.value(), scrolloff_limit);
    }
    const bool refused = std::get<0>(row) == detail::tab_stop_option_name &&
                         !TabStop::of(static_cast<std::size_t>(value.value())).has_value();
    return refused ? std::nullopt : value;
}

// 数の option の `=` `+=` `-=` `^=` を `name=<値>` へ（#1561）。値は今の値から計算し、負と範囲の
// 外は E474 と同じ失敗（Vim の端末は E487・`-es` は負を受けるが窓のある Vim に揃える）。
// tabstop は 1〜9999 の外も同じ失敗（Vim の E487 と E474）。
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
    const auto placed = number_placed(row.value(), result);
    if (!placed.has_value())
    {
        return std::unexpected(ExFailure::invalid_argument);
    }
    return number_text(row.value(), placed.value());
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

// `{name}<`（局所の値を大域の値へ戻す・Vim の OPT_LOCAL）。大域の値を置き直す形へ写す（#1561）。
// 文書ごとの層を持つ字下げの 4 つは設定の既定の値で、`:set x<` は今の文書の上書きを外す（#2463）。
// ほかの option は値が 1 つなので今の値。真偽と数の表に無ければ値なし。
[[nodiscard]] std::optional<std::string> local_copy_text(std::string_view option,
                                                         const EditorSettings &settings,
                                                         const ExWindowState &window)
{
    if (!option.ends_with('<'))
    {
        return std::nullopt;
    }
    const std::string_view name = option.substr(0, option.size() - 1);
    ExWindowState standard = window;
    standard.set_scope = ExSetScope::standard;
    const auto switched = switch_named(name);
    if (switched.has_value())
    {
        return switch_text(switched.value(), switch_value(switched.value(), settings, standard));
    }
    const auto number = number_named(name);
    if (number.has_value())
    {
        return number_text(number.value(), number_value_of(number.value(), settings, standard));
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

// 値を変えられない行（magic・#1561）の置く形。今の値と同じなら受けて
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

// 今までの読みが知らない名前の続き（#1561・#2336）。今までの代わりの読み（unknown_fallback）が
// 知らなければ、Vim に在る名前の表で読む（ADR 0207）。表の答えは設定を載せないので、窓の決め直し
// は立たない。
[[nodiscard]] std::optional<std::expected<ExResult, ExEvaluationFailure>>
unknown_continued(std::string_view read, std::string_view typed, const EditorSettings &settings,
                  const ExWindowState &window)
{
    if (auto fallback = unknown_fallback(read, settings, window); fallback.has_value())
    {
        return fallback;
    }
    // 名前だけの引数は、値を持つ option なら問い（Vim の do_set・`set ff` は `set ff?`）。今までの
    // 道が問いを読めれば答える（#2336 のレビュー 2）。
    if (!read.empty() &&
        std::ranges::all_of(read, [](char letter) { return letter >= 'a' && letter <= 'z'; }))
    {
        auto asked = read_set_option(std::string(read) + "?", settings, window);
        if (asked.has_value())
        {
            return asked;
        }
    }
    return detail::ex_table_option(typed);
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
        return indent_width_refusal(option, window, rewritten.value().error());
    }
    // 窓の決め直し（#1524）は書き換えた後の形で見る（`so&` `hls!` `invwrap` も値を置く・Vim の
    // do_set は反転と既定値でも check_redraw を通る）。
    const std::string read = rewritten.has_value() ? std::move(rewritten).value().value() : option;
    auto result = read_set_option(read, settings, window);
    if (!result && is_unknown_option(result.error()))
    {
        auto continued = unknown_continued(read, typed, settings, window);
        if (continued.has_value())
        {
            result = std::move(continued).value();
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
            arguments.push_back(ex_trimmed(text));
            break;
        }
        const std::size_t end = argument_length(text);
        arguments.push_back(text.substr(0, end));
        text = ex_trimmed(text.substr(end));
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

// 次の引数が置いた窓の記憶の値を、重ねた答えと窓の状態の両方へ写す（置いていなければ何もしない）。
template <typename Value>
void remembered(std::optional<Value> &combined, const std::optional<Value> &next, Value &window)
{
    if (next.has_value())
    {
        combined = next;
        window = next.value();
    }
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
    remembered(combined.incsearch, next.incsearch, window.incsearch);
    remembered(combined.wrapscan, next.wrapscan, window.wrapscan);
    remembered(combined.joinspaces, next.joinspaces, window.joinspaces);
    remembered(combined.indent, next.indent, window.indent);
    remembered(combined.local_indent, next.local_indent, window.local_indent);
    remembered(combined.restore_window, next.restore_window, window.restore_window);
    remembered(combined.whichwrap, next.whichwrap, window.whichwrap);
    if (next.display.has_value())
    {
        combined.display = next.display;
    }
    std::ranges::move(next.unapplied, std::back_inserter(combined.unapplied));
    combined.rechecks_window = combined.rechecks_window || next.rechecks_window;
    combined.reads_restore_window = combined.reads_restore_window || next.reads_restore_window;
    combined.asks_typing_sound = combined.asks_typing_sound || next.asks_typing_sound;
}

// `:set` の 1 行（#1561）。引数が 1 つなら今までどおりの答え。複数なら左から順に読んで答えを
// 重ね、知らせは並べる。誤りの引数（受けない形・命令の要求を持つ答え）で止まり、最初の引数なら
// その失敗、2 つ目より後なら前の分の答えに止まった理由（stopped）を添える（Vim の do_set は誤りの
// 引数で止まり、前に置いた値は残す・実測）。設定は重ねた 1 つなので保存は 1 回。
// 重ねている設定と窓の状態（次の引数はこれで読む）。
using SetPlace = std::pair<EditorSettings, ExWindowState>;

// 受けたが効かない引数に、行の中の位置を書く（ExUnapplied の argument）。
[[nodiscard]] std::expected<ExResult, ExEvaluationFailure>
at_argument(std::expected<ExResult, ExEvaluationFailure> answer, std::size_t index)
{
    if (answer.has_value())
    {
        for (ExUnapplied &entry : answer.value().unapplied)
        {
            entry.argument = index;
        }
    }
    return answer;
}

// 次の引数の答えを重ねられれば重ねて知らせを並べる（止まった引数の答えでも、`sw=-1` の sw=8 の
// ように値を持つなら写す・Vim の do_set は誤りの前に値を置く）。重ねたら真。
[[nodiscard]] bool stacked(ExResult &combined, std::string &message,
                           std::expected<ExResult, ExEvaluationFailure> next, SetPlace &place)
{
    if (!next.has_value() || carries_request(next.value()))
    {
        return false;
    }
    if (next.value().unapplied.empty())
    {
        message += (message.empty() ? "" : " ") + std::string(next.value().message.text());
    }
    merge_set_result(combined, std::move(next).value(), place.first, place.second);
    return true;
}

// 並べた行の効かない引数の知らせ。種類の印は 1 回だけ置き、名前を「, 」で並べる（`Not supported
// yet: textwidth, colorcolumn`・#2336 のレビュー 7）。種類は最初に出た順。
[[nodiscard]] std::string unapplied_text(const std::vector<ExUnapplied> &entries)
{
    std::vector<std::pair<std::string_view, std::string>> kinds;
    for (const ExUnapplied &entry : entries)
    {
        const std::string_view prefix = detail::ex_unapplied_prefix(entry.treatment);
        auto kind =
            std::ranges::find(kinds, prefix, &std::pair<std::string_view, std::string>::first);
        if (kind == kinds.end())
        {
            kinds.emplace_back(prefix, entry.shown);
            continue;
        }
        kind->second += ", " + entry.shown;
    }
    std::string text;
    for (const auto &[prefix, names] : kinds)
    {
        text += (text.empty() ? "" : " ") + std::string(prefix) + names;
    }
    return text;
}

// 効いた物の答えの後に、効かない引数の知らせを並べる。
[[nodiscard]] std::string with_unapplied(std::string message,
                                         const std::vector<ExUnapplied> &entries)
{
    const std::string unapplied = unapplied_text(entries);
    message += (message.empty() || unapplied.empty() ? "" : " ") + unapplied;
    return message;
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
        auto next = at_argument(set_option(arguments[index], place.first, place.second), index);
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
    combined.message = clipped_display_text(with_unapplied(message, combined.unapplied)).value();
    return combined;
}
} // namespace

namespace detail
{
std::expected<ExResult, ExEvaluationFailure> ex_set_command(std::string_view argument,
                                                            const EditorSettings &settings,
                                                            const ExWindowState &window)
{
    return set_command(argument, settings, window);
}

std::vector<std::string_view> ex_set_arguments(std::string_view text)
{
    return set_arguments(text);
}

ExResult ex_highlight_result(VimSearchHighlight highlight)
{
    return highlight_result(highlight);
}
} // namespace detail
} // namespace nenenib::core
