// 手で書くカスタマイズのファイル `.nibrc` を起動で 1 回読んで重ねる（ADR 0206 の決定 3・#2373 の
// 段 2）。読むのは窓が作成の終わり（最初の frame を描いた後・窓のループの前）に送る合図 ReadNibrc
// の 1 回だけ。起動では settings.vN も `.nibrc` も書かない（値は効かせるだけで、後で設定を保存する
// 道が効いている値を書く・採用案 §3.1）。
#include "EditorController.hpp"

#include "DisplayText.hpp"
#include "EditorSettings.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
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

// 知らせは 1 行。起動の途中で立った知らせ（前回のタブ・配色）があればステータスにはそれを残す
// （構築の終わりと同じ順）が、`.nibrc` の知らせも捨てずに `:messages` の履歴へ載せる（先の知らせを
// 先に集めてから・古い順を保つ）。ステータスに出したときだけ描き直す。
void EditorController::note_nibrc(core::DisplayText notice)
{
    if (state_.command_message().has_value())
    {
        record_message();
        remember_message(notice);
        return;
    }
    state_ = state_.with_command_message(std::move(notice));
    repaint_ = true;
}

// 重ねた値を効かせる。設定は adopt_settings の 1 本（書かない）、窓の記憶は Vim の状態の 3 つ
// （hlsearch・incsearch・wrapscan）。字下げと 'whichwrap' は設定の値の写しなので設定の側で効く。
// 'restorewindow' の行は core が誤り（window_value）として飛ばす（window.v1 を書かないため・
// ADR 0206 の 2026-12-18 の追補 4）。描き直しは絵に効く値が違うときだけ。
void EditorController::adopt_nibrc(const core::NibrcOverlay &overlay)
{
    const core::EditorSettings before = state_.settings();
    bool redraw = core::affects_look(before, overlay.settings);
    if (!core::same_settings(before, overlay.settings))
    {
        // 設定の面と同じ 1 本（wrap の窓の決め直し・表示言語の解決し直し・言語サーバー）。
        preview_settings(overlay.settings);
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
