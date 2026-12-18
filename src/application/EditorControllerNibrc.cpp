// 手で書くカスタマイズのファイル `.nibrc` を起動で 1 回読んで重ねる（ADR 0206 の決定 3・#2373 の
// 段 2）。読むのは窓が作成の終わり（最初の frame を描いた後・窓のループの前）に送る合図 ReadNibrc
// の 1 回だけ。起動では settings.vN も `.nibrc` も書かない（値は効かせるだけで、後で設定を保存する
// 道が効いている値を書く・採用案 §3.1）。
#include "EditorController.hpp"

#include "DisplayText.hpp"
#include "EditorSettings.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
#include "ResolvedLanguage.hpp"
#include "UiMessage.hpp"
#include "VimState.hpp"

#include <optional>
#include <string>
#include <utility>

namespace nenenib::application
{
// 窓で 1 回だけ読む。ファイルが無ければ何も変えず、描き直しも頼まない（今の起動と同じ仕事の数）。
void EditorController::accept(const ReadNibrc &)
{
    repaint_ = false;
    if (std::exchange(nibrc_read_, true))
    {
        return;
    }
    const auto read = ports_.nibrc.read();
    if (!read)
    {
        note_nibrc(nibrc_failure_notice(read.error()));
        return;
    }
    const std::optional<NibrcSource> &source = read.value();
    if (!source.has_value())
    {
        return;
    }
    const std::string &bytes = source.value().bytes;
    if (core::nibrc_wide_encoding(bytes))
    {
        note_nibrc(ui_notice(core::UiMessage::nibrc_wide_encoding));
        return;
    }
    const auto overlay =
        core::nibrc_overlay(bytes, state_.settings(), ex_window_state(), state_.themes());
    adopt_nibrc(overlay);
    const auto skipped = core::nibrc_skipped_text(overlay, state_.display_language());
    if (!skipped.has_value())
    {
        return;
    }
    // 文は表の行に打った名前を差し込んだもの。名前は評価が UTF-8 と字を確かめた後の物なので、
    // 読めないことは無いが、読めなければ知らせを出さない（値は効いたまま）。
    auto shown = core::DisplayText::parse(skipped.value());
    if (shown)
    {
        note_nibrc(std::move(shown).value());
    }
}

// 読めなかった理由の 1 行（採用案 §1.4）。
core::DisplayText EditorController::nibrc_failure_notice(NibrcFailure failure) const
{
    switch (failure)
    {
    case NibrcFailure::too_large:
        return ui_notice(core::UiMessage::nibrc_too_large,
                         {std::to_string(core::nibrc_byte_limit / 1024U)});
    case NibrcFailure::unreadable:
        return ui_notice(core::UiMessage::nibrc_unreadable);
    }
    std::unreachable();
}

// 知らせは 1 行。起動の途中で立った知らせ（前回のタブ・配色）があればそれを残す（構築の終わりと
// 同じ順）。出したときだけ描き直す。
void EditorController::note_nibrc(core::DisplayText notice)
{
    if (state_.command_message().has_value())
    {
        return;
    }
    state_ = state_.with_command_message(std::move(notice));
    repaint_ = true;
}

// 重ねた値を効かせる。設定は adopt_settings の 1 本（書かない）、窓の記憶は Vim の状態の 3 つ
// （hlsearch・incsearch・wrapscan）。字下げと 'whichwrap' は設定の値の写しなので設定の側で効く。
// 'restorewindow' は window.v1 の値で、窓はもう置いた後なので起動では写さない（書かないため・
// ADR 0206 の 2026-12-18 の追補）。描き直しは絵に効く値が違うときだけ。
void EditorController::adopt_nibrc(const core::NibrcOverlay &overlay)
{
    const core::EditorSettings before = state_.settings();
    bool redraw = core::affects_look(before, overlay.settings);
    if (!core::same_settings(before, overlay.settings))
    {
        adopt_settings(overlay.settings);
        // 表示言語は希望値が変わったときだけ解決し直す。OS を観測するのは system を選んだときだけ
        // （`:set language=` と同じ・ADR 0123 の追補 2026-11-13 の決定 2）。
        if (before.ui_language != overlay.settings.ui_language)
        {
            const bool follows_windows =
                overlay.settings.ui_language == core::DisplayLanguageChoice::system;
            state_ = state_.with_display_language(core::resolved_language(
                overlay.settings.ui_language,
                follows_windows ? ports_.ui_language.observe() : std::nullopt));
        }
    }
    core::VimState vim = state_.vim();
    redraw = redraw || vim.highlight != overlay.window.highlight;
    if (vim.highlight != overlay.window.highlight || vim.incsearch != overlay.window.incsearch ||
        vim.wrapscan != overlay.window.wrapscan)
    {
        vim.highlight = overlay.window.highlight;
        vim.incsearch = overlay.window.incsearch;
        vim.wrapscan = overlay.window.wrapscan;
        state_ = state_.with_vim(std::move(vim));
    }
    repaint_ = repaint_ || redraw;
}
} // namespace nenenib::application
