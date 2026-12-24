#include "ExSettingsOf.hpp"

#include "VimSearchHighlight.hpp"

#include <utility>

namespace nenenib::core
{
namespace
{
// 文書・窓・タブ・編集・一覧に働く命令の要求か（`:noh` の suspended と `:LspLog` を含む）。
[[nodiscard]] bool requests_command(const ExResult &result) noexcept
{
    const bool edits = result.line.has_value() || result.substitute.has_value() ||
                       result.lines.has_value() || result.global.has_value() ||
                       result.delmarks.has_value();
    const bool moves = result.tab.has_value() || result.palette.has_value() ||
                       result.document.has_value() || result.window.has_value() ||
                       result.resize.has_value() || result.window_path.has_value() ||
                       result.view.has_value() || result.print.has_value() ||
                       result.preview.has_value() || result.root.has_value();
    const bool paused =
        result.highlight.has_value() && result.highlight.value() == VimSearchHighlight::suspended;
    const bool log = result.lsp.has_value() && result.lsp.value() == ExLspRequest::log;
    return edits || moves || paused || log;
}

// controller が答える値の要求の形（どれも無ければ値なし）。
[[nodiscard]] std::optional<ExAnswerKind> answered_kind(const ExResult &result) noexcept
{
    if (result.clipboard.has_value())
    {
        return result.clipboard.value() == ExClipboardRequest::show ? ExAnswerKind::asked
                                                                    : ExAnswerKind::answered;
    }
    if (result.lsp.has_value())
    {
        return result.lsp.value() == ExLspRequest::show ? ExAnswerKind::asked
                                                        : ExAnswerKind::answered;
    }
    if (result.display_language.has_value())
    {
        return result.display_language.value().chosen.has_value() ? ExAnswerKind::answered
                                                                  : ExAnswerKind::asked;
    }
    return std::nullopt;
}

// 要求を持つ答えの形（要求が無ければ値なし）。
[[nodiscard]] std::optional<ExAnswerKind> requested_kind(const ExResult &result) noexcept
{
    if (result.syntax.has_value())
    {
        return ExAnswerKind::syntax;
    }
    if (result.format.has_value() || result.language.has_value() || result.display.has_value())
    {
        return ExAnswerKind::document_value;
    }
    if (result.map.has_value())
    {
        return result.map.value().verb == ExMapVerb::list ? ExAnswerKind::asked
                                                          : ExAnswerKind::mapped;
    }
    return answered_kind(result);
}

// 設定か窓の記憶に値を置くか。
[[nodiscard]] bool places_value(const ExResult &result) noexcept
{
    const bool saved = result.settings.has_value() || result.indent.has_value() ||
                       result.local_indent.has_value() || result.whichwrap.has_value();
    const bool remembered = result.highlight.has_value() || result.incsearch.has_value() ||
                            result.wrapscan.has_value() || result.restore_window.has_value() ||
                            result.joinspaces.has_value();
    return saved || remembered;
}

// controller が答える値の置く形が設定を変えるか。
[[nodiscard]] bool answers_setting(const ExResult &result) noexcept
{
    const bool clipboard =
        result.clipboard.has_value() && result.clipboard.value() != ExClipboardRequest::show;
    const bool lsp = result.lsp.has_value() && (result.lsp.value() == ExLspRequest::enable ||
                                                result.lsp.value() == ExLspRequest::disable);
    const bool language =
        result.display_language.has_value() && result.display_language.value().chosen.has_value();
    return clipboard || lsp || language;
}

void place_answered(const ExResult &result, EditorSettings &settings)
{
    if (result.clipboard.has_value() && result.clipboard.value() != ExClipboardRequest::show)
    {
        settings.clipboard_unnamed = result.clipboard.value() == ExClipboardRequest::enable;
    }
    if (result.lsp.has_value() && result.lsp.value() == ExLspRequest::enable)
    {
        settings.lsp = true;
    }
    if (result.lsp.has_value() && result.lsp.value() == ExLspRequest::disable)
    {
        settings.lsp = false;
    }
    if (result.display_language.has_value() && result.display_language.value().chosen.has_value())
    {
        settings.ui_language = result.display_language.value().chosen.value();
    }
}
} // namespace

ExAnswerKind ex_answer_kind(const ExResult &result) noexcept
{
    if (requests_command(result))
    {
        return ExAnswerKind::command;
    }
    const auto requested = requested_kind(result);
    if (requested.has_value())
    {
        return requested.value();
    }
    return places_value(result) ? ExAnswerKind::placed : ExAnswerKind::asked;
}

std::optional<EditorSettings> ex_settings_of(const ExResult &result, const EditorSettings &settings)
{
    if (!result.settings.has_value() && !result.indent.has_value() &&
        !result.whichwrap.has_value() && !answers_setting(result))
    {
        return std::nullopt;
    }
    EditorSettings placed = result.settings.value_or(settings);
    if (result.indent.has_value())
    {
        placed.indent = result.indent.value();
    }
    if (result.whichwrap.has_value())
    {
        placed.whichwrap = result.whichwrap.value();
    }
    place_answered(result, placed);
    return placed;
}

ExWindowState ex_window_of(const ExResult &result, ExWindowState window)
{
    if (result.highlight.has_value())
    {
        window.highlight = requested_highlight(window.highlight, result.highlight.value());
    }
    window.incsearch = result.incsearch.value_or(window.incsearch);
    window.wrapscan = result.wrapscan.value_or(window.wrapscan);
    window.joinspaces = result.joinspaces.value_or(window.joinspaces);
    window.restore_window = result.restore_window.value_or(window.restore_window);
    if (result.indent.has_value())
    {
        window.indent = result.indent.value();
    }
    window.local_indent = result.local_indent.value_or(window.local_indent);
    if (result.whichwrap.has_value())
    {
        window.whichwrap = result.whichwrap.value();
    }
    return window;
}
} // namespace nenenib::core
