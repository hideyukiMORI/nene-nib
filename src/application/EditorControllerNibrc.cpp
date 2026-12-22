// 手で書くカスタマイズのファイル `.nibrc` を起動で 1 回読んで重ねる（ADR 0206 の決定 3・#2373 の
// 段 2）。読むのは窓が作成の終わり（最初の frame を描いた後・窓のループの前）に送る合図 ReadNibrc
// の 1 回だけ。起動では settings.vN も `.nibrc` も書かない（値は効かせるだけで、後で設定を保存する
// 道が効いている値を書く・採用案 §3.1）。
#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "DiagnosticsCount.hpp"
#include "DiagnosticsOrigin.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "EditorSettings.hpp"
#include "FileFolder.hpp"
#include "FilePath.hpp"
#include "Nibrc.hpp"
#include "NibrcLimits.hpp"
#include "Offset.hpp"
#include "OpenFailureReply.hpp"
#include "OpenedAs.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "UiMessage.hpp"
#include "VimState.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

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

// 「カスタマイズを開く」（#2443・D174・採用案 §6 の段
// 3）。効いている方（found・起動の読みと同じ決め） を開く道は Ctrl+O と同じ open_document の 1
// 本で、開けなければ 1 行の知らせ。どちらも無ければ直下の
// 名前で雛形のタブを開く。ファイルはここでは作らず、保存したときに作る（起動と開く道でファイルを
// 書かない・ADR 0206 の 2026-12-23 の追補 2）。雛形のタブはまだ在らないファイルなので未保存の印が
// 付き、閉じるときは「保存しますか」を聞く。同じ名前のタブが既に開いていればそこへ切り替える。
void EditorController::accept(const OpenCustomization &)
{
    if (const auto found = ports_.nibrc.found(); found.has_value())
    {
        open_document(found.value(), OpenFailureReply::notice, OpenedAs::pinned);
        return;
    }
    const auto places = ports_.nibrc.places();
    if (places.empty())
    {
        state_ = state_.with_command_message(ui_notice(core::UiMessage::nibrc_no_place));
        return;
    }
    const core::FilePath &direct = places.front();
    if (const auto open = open_tab_of(direct); open.has_value())
    {
        reach_open_tab(open.value(), OpenedAs::pinned);
        return;
    }
    auto text = core::TextBuffer::from_utf8(core::nibrc_template(state_.display_language()));
    if (!text)
    {
        return;
    }
    interrupt_vim_wait_for_open();
    state_ = state_.with_composition(std::nullopt);
    place_opened(std::move(text).value(), Document{direct, core::TextEncoding::utf8, std::nullopt});
    mark_opened(OpenedAs::pinned);
}

// 落ち着いた合図（#2443）。`.nibrc` のタブのままで本文が最後の検査の後に変わっていれば、ここで
// 作り直す（出口の settle_nibrc_diagnostics は同じ鍵を見て何もしない）。描き直しは作り直したとき
// だけ。
void EditorController::accept(const NibrcCheckTick &)
{
    repaint_ = false;
    if (!nibrc_document())
    {
        return;
    }
    const NibrcChecked now{state_.autosave_ids().at(state_.active_tab()),
                           state_.history().revision(), state_.display_language()};
    if (nibrc_checked_ != std::optional{now})
    {
        check_nibrc();
    }
}

// アクティブな文書が `.nibrc` の置き場の 1 つか（#2443）。比べは段 2 の置き場と同じ畳み方の
// core::same_folder（ASCII の大小・`\` `/`）で、ファイルに触れない。無題は経路を読むだけで抜ける。
bool EditorController::nibrc_document() const noexcept
{
    const auto &path = state_.document().path;
    if (!path.has_value())
    {
        return false;
    }
    return std::ranges::any_of(ports_.nibrc.places(), [&path](const core::FilePath &place)
                               { return core::same_folder(place, path.value()); });
}

// 意図の出口で、`.nibrc` のタブの診断をどうするかを決める 1 か所（#2443・ADR 0206 の 2026-12-23 の
// 追補 3）。`.nibrc` でない文書は出どころの欄を 1 つ読むだけで抜ける（`.nibrc` の診断が残って
// いれば消す・名前を変えて `.nibrc` でなくなった文書）。`.nibrc` の文書は、初めて見た（開いた・
// 切り替えた・名前を付けた）か表示言語が変わったらすぐ作り、本文だけが変わったら落ち着きの待ちを
// 頼む（打鍵のたびに全文を検査しない）。待ちの間の古い診断は編集の 1 本がずらして見せる。
void EditorController::settle_nibrc_diagnostics()
{
    nibrc_check_timer_ = false;
    if (!nibrc_document())
    {
        if (state_.diagnostics_origin() == DiagnosticsOrigin::nibrc)
        {
            state_ = state_.with_diagnostics({}, 0, core::DiagnosticsCount::complete,
                                             DiagnosticsOrigin::language_server);
        }
        return;
    }
    const NibrcChecked now{state_.autosave_ids().at(state_.active_tab()),
                           state_.history().revision(), state_.display_language()};
    const bool shown = state_.diagnostics_origin() == DiagnosticsOrigin::nibrc;
    if (shown && nibrc_checked_ == std::optional{now})
    {
        return;
    }
    const bool edited = shown && nibrc_checked_.has_value() &&
                        std::get<0>(nibrc_checked_.value()) == std::get<0>(now) &&
                        std::get<2>(nibrc_checked_.value()) == std::get<2>(now);
    if (edited)
    {
        // 張るのはこの意図で本文の改訂番号が変わったときだけ（本文を変えない合図や操作
        // （PreviewTick・CaretMotionTick など）で張り直すと、落ち着きの待ちが切れない）。
        if (nibrc_timed_revision_ != std::optional{std::get<1>(now)})
        {
            nibrc_timed_revision_ = std::get<1>(now);
            nibrc_check_timer_ = true;
        }
        return;
    }
    check_nibrc();
}

// `.nibrc` の検査を 1 回やり直して、アクティブな文書の診断に置く（#2443）。検査は起動の重ねと同じ
// core の nibrc_overlay の 1 本（土台は今の設定と窓の状態）、写しは nibrc_diagnostics の 1 本。
// 上限を超えて数だけ数えた問題があれば件数に `+` を付ける（ADR 0161 の決定 2 と同じ打ち切り）。
// 本文が上限（64 KiB）を超えるなら全文を写さず、起動の読み（`NibrcPort::read` の too_large）と
// 同じく「大きすぎて読まない」の 1 件だけ（1 行目の頭）にする。
void EditorController::check_nibrc()
{
    const core::TextBuffer &text = state_.text();
    const auto overlay =
        text.size_bytes() > core::nibrc_byte_limit
            ? core::NibrcOverlay{state_.settings(),
                                 ex_window_state(),
                                 {core::nibrc_too_large_issue()}}
            : core::nibrc_overlay(text.text_range(core::Offset{0}, core::Offset{text.size_bytes()}),
                                  state_.settings(), ex_window_state(), state_.themes());
    const auto count =
        overlay.dropped > 0 ? core::DiagnosticsCount::truncated : core::DiagnosticsCount::complete;
    const std::size_t revision = state_.history().revision();
    state_ = state_.with_diagnostics(core::nibrc_diagnostics(overlay, state_.display_language()),
                                     revision, count, DiagnosticsOrigin::nibrc);
    nibrc_checked_ = NibrcChecked{state_.autosave_ids().at(state_.active_tab()), revision,
                                  state_.display_language()};
    nibrc_timed_revision_.reset();
    repaint_ = true;
}
} // namespace nenenib::application
