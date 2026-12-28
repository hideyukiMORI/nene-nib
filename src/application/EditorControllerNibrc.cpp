// 手で書くカスタマイズのファイル `.nibrc` を起動で 1 回読んで重ねる（ADR 0206 の決定 3・#2373 の
// 段 2）。読むのは窓が作成の終わり（最初の frame を描いた後・窓のループの前）に送る合図 ReadNibrc
// の 1 回だけ。起動では settings.vN も `.nibrc` も書かない（値は効かせるだけで、後で設定を保存する
// 道が効いている値を書く・採用案 §3.1）。
#include "EditorController.hpp"

#include "AutosaveId.hpp"
#include "Column.hpp"
#include "DiagnosticsCount.hpp"
#include "DiagnosticsOrigin.hpp"
#include "DiskState.hpp"
#include "DisplayText.hpp"
#include "Document.hpp"
#include "EditorSettings.hpp"
#include "FileFolder.hpp"
#include "FilePath.hpp"
#include "LandingPlace.hpp"
#include "LineNumber.hpp"
#include "Nibrc.hpp"
#include "NibrcChange.hpp"
#include "NibrcLimits.hpp"
#include "NibrcOverlay.hpp"
#include "NibrcRewrite.hpp"
#include "NibrcWriteFailure.hpp"
#include "Offset.hpp"
#include "OpenFailureReply.hpp"
#include "OpenNibrcLine.hpp"
#include "OpenedAs.hpp"
#include "ProjectHitLanding.hpp"
#include "SaveDocument.hpp"
#include "SettingsOpen.hpp"
#include "SettingsRow.hpp"
#include "SettingsRows.hpp"
#include "SettingsSubject.hpp"
#include "TabMissReason.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"
#include "TextPosition.hpp"
#include "UiMessage.hpp"
#include "UiTexts.hpp"
#include "VimState.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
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
    const auto overlay = overlay_nibrc(bytes);
    adopt_nibrc(overlay);
    settle_nibrc(bytes);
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
    Document document{direct, core::TextEncoding::utf8, std::nullopt};
    // 外で先に出来ていたら、保存の前の確かめが聞く（#2251）。
    document.disk = DiskState::unwritten;
    place_opened(std::move(text).value(), std::move(document));
    mark_opened(OpenedAs::pinned);
}

namespace
{
// 設定の行 subject の番号（lines は core::settings_rows の順・無ければ 0）。
[[nodiscard]] std::size_t nibrc_line_of(const std::vector<std::size_t> &lines,
                                        const core::SettingsSubject &subject)
{
    const auto row = std::ranges::find(core::settings_rows, subject, &core::SettingsRow::subject);
    const auto index = static_cast<std::size_t>(row - core::settings_rows.begin());
    return index < lines.size() ? lines.at(index) : 0;
}
} // namespace

// 札の行の番号（D176 の (3)）。読むのは面を開いたときの 1 回で、開いている間の外の変更は追わない。
// 読めなければ札を出さない（起動と保存の知らせが理由を出している）。
void EditorController::read_settings_nibrc_lines()
{
    if (!settings_.has_value() || !nibrc_settled_.has_value())
    {
        return;
    }
    const auto source = ports_.nibrc.read().value_or(std::nullopt);
    if (!source.has_value())
    {
        return;
    }
    SettingsOpen &open = settings_.value();
    open.nibrc_lines = core::nibrc_settings_lines(source.value().bytes, state_.settings(),
                                                  ex_window_state(), state_.themes());
    open.nibrc = source.value().path;
}

// 札を押した: 面を閉じて書いてから開く（書き直しは行の数を変えないので、番号は同じ行を指す）。
// 着地は全文検索の当たりと同じ 1 本（裏で開く場合も意図の出口で置く）。
void EditorController::accept(const OpenNibrcLine &intent)
{
    if (!settings_.has_value() || !settings_.value().nibrc.has_value())
    {
        return;
    }
    const core::FilePath path = settings_.value().nibrc.value();
    const std::size_t line = nibrc_line_of(settings_.value().nibrc_lines, intent.subject);
    close_settings();
    const bool opened = open_tab_of(path).has_value();
    const auto land = [this, &path](std::size_t number)
    {
        project_landing_ = ProjectHitLanding{
            path, LandingPlace{core::TextPosition{core::LineNumber{number}, core::Column{1}}}};
    };
    land(line);
    open_document(path, OpenFailureReply::notice, OpenedAs::pinned);
    if (opened && project_landing_.has_value())
    {
        land(nibrc_line_in_tab(intent.subject).value_or(line));
    }
    land_project_hit();
}

// 開いていた `.nibrc` のタブの本文で、設定 subject を決めている行（未保存の行の足し引きでディスクの
// 番号とずれる・#2487 のレビュー L3）。無ければ値なし。
std::optional<std::size_t>
EditorController::nibrc_line_in_tab(const core::SettingsSubject &subject) const
{
    const core::TextBuffer &text = state_.text();
    if (!nibrc_document() || text.size_bytes() > core::nibrc_byte_limit)
    {
        return std::nullopt;
    }
    const std::size_t line =
        nibrc_line_of(core::nibrc_settings_lines(text.text(), state_.settings(), ex_window_state(),
                                                 state_.themes()),
                      subject);
    return line == 0 ? std::nullopt : std::optional{line};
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
    return path.has_value() && nibrc_place(path.value()).has_value();
}

// path が置き場の何番目か（読む順）。`.nibrc` のタブか・保存先が `.nibrc` かの比べはこの 1 本。
std::optional<std::size_t> EditorController::nibrc_place(const core::FilePath &path) const noexcept
{
    const auto places = ports_.nibrc.places();
    const auto found = std::ranges::find_if(places, [&path](const core::FilePath &place)
                                            { return core::same_folder(place, path); });
    return found == places.end()
               ? std::nullopt
               : std::optional{static_cast<std::size_t>(std::distance(places.begin(), found))};
}

// 今の設定と窓の状態の上に重ねる（起動・タブの診断・保存の検査・保存の後の 1 本）。上限を超える
// 中身は行に分けず、「大きすぎて読まない」の 1 件だけにする（起動の読みの too_large と同じ）。
core::NibrcOverlay EditorController::overlay_nibrc(std::string_view bytes) const
{
    return bytes.size() > core::nibrc_byte_limit
               ? core::NibrcOverlay{state_.settings(),
                                    ex_window_state(),
                                    {core::nibrc_too_large_issue()}}
               : core::nibrc_overlay(bytes, state_.settings(), ex_window_state(), state_.themes());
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
            : overlay_nibrc(text.text_range(core::Offset{0}, core::Offset{text.size_bytes()}));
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

namespace
{
// 書くバイト列の中の最初の誤りを、本文の位置へ写す。BOM と改行の形の違いで先頭からの位置はずれる
// ので、行と、行の中のバイトの位置で写す。UTF-8 でない文字コードは行の頭に置く。
[[nodiscard]] core::Offset first_error_at(std::string_view bytes, const core::NibrcOverlay &overlay,
                                          const core::TextBuffer &text, core::TextEncoding encoding)
{
    const auto [number, inside] = core::nibrc_first_error(bytes, overlay);
    if (number == 0)
    {
        return core::Offset{0};
    }
    const core::LineNumber line{number};
    const core::Offset start = text.line_start(line);
    if (encoding != core::TextEncoding::utf8 && encoding != core::TextEncoding::utf8_bom)
    {
        return start;
    }
    return core::Offset{std::min(start.value + inside, text.line_end(line).value)};
}
} // namespace

// path に書いたら、それが効く `.nibrc` になるか: 置き場の 1 つで、読む順で先の置き場が無い（直下が
// 在る間の `~/.config/nib/nibrc` は効いていない）。置き場でなければファイルに触れずに偽。
bool EditorController::nibrc_in_effect_at(const core::FilePath &path)
{
    const auto place = nibrc_place(path);
    if (!place.has_value())
    {
        return false;
    }
    const auto found = ports_.nibrc.found();
    return !found.has_value() || nibrc_place(found.value()).value_or(0) >= place.value();
}

// 保存を断るか（D143・#2472）。断るのは、書いた後に効く `.nibrc`
// への保存だけ。検査は起動とタブの診断と同じ overlay_nibrc の 1
// 本で、見るのは実際に書くバイト列（起動が読む物）。
// 文字コードで書けない本文は断らずに保存の道へ進め、今の失敗の道が理由を出す。
std::optional<EditorController::NibrcRefusal>
EditorController::nibrc_refusal(const core::TextBuffer &text, const Document &document,
                                const SaveDocument &intent)
{
    if (!nibrc_in_effect_at(intent.path))
    {
        return std::nullopt;
    }
    std::string held;
    const auto parts = encoded_parts(text, intent.encoding,
                                     save_line_ending_of(document, text.line_ending()), held);
    if (!parts)
    {
        return std::nullopt;
    }
    std::string bytes;
    for (const std::string_view part : parts.value())
    {
        bytes += part;
    }
    if (core::nibrc_wide_encoding(bytes))
    {
        return NibrcRefusal{ui_notice(core::UiMessage::nibrc_refused_file,
                                      {core::ui_text(core::UiMessage::nibrc_wide_encoding,
                                                     state_.display_language())}),
                            core::Offset{0}};
    }
    const auto overlay = overlay_nibrc(bytes);
    const auto refused = core::nibrc_refused_text(overlay, state_.display_language());
    if (!refused.has_value())
    {
        return std::nullopt;
    }
    // 名前は評価が UTF-8 と字を確かめた後の物。知らせに出来ない字があっても、断るのは変えない。
    auto notice = core::DisplayText::parse(refused.value());
    return NibrcRefusal{
        notice ? std::move(notice).value()
               : ui_notice(core::UiMessage::notice_tab_nibrc_errors, {intent.path.file_name()}),
        first_error_at(bytes, overlay, text, intent.encoding)};
}

bool EditorController::nibrc_save_refused()
{
    const Document &document = state_.document();
    return document.path.has_value() &&
           nibrc_refusal(state_.text(), document,
                         SaveDocument{document.path.value(), document.encoding})
               .has_value();
}

// 見ている文書の保存を断ったら、最初の誤りへキャレットを置き、タブの診断を今の本文に合わせ、1 行
// 知らせる（箱は出さない・採用案 §2）。再生の中なら残りの鍵を打ち切る（reject）。
bool EditorController::refused_nibrc_save(const SaveDocument &intent)
{
    auto refusal = nibrc_refusal(state_.text(), state_.document(), intent);
    if (!refusal.has_value())
    {
        return false;
    }
    auto &[notice, landing] = refusal.value();
    land_caret(landing);
    if (nibrc_document())
    {
        check_nibrc();
    }
    nibrc_refused_ = notice;
    reject(std::move(notice));
    if (intent.answering.has_value())
    {
        answer_miss_ = TabMissReason::nibrc_errors;
    }
    return true;
}

bool EditorController::may_save(const SaveDocument &intent)
{
    return !refused_nibrc_save(intent) && guarded_save(intent);
}

// 保存が通った後（D167・#2472）。書いたのが今効く 1 枚なら、起動と同じ「読んで重ねる」道で効かせ、
// settings.vN に効いている値を書く。起動で重ねた値はまだ書いていないことがあるので、値が今と同じ
// でも書く。書けなければ設定の面と同じく、窓を閉じるときにもう 1 回だけ試す。
void EditorController::adopt_saved_nibrc(const core::FilePath &path)
{
    if (!nibrc_place(path).has_value())
    {
        return;
    }
    const auto read = ports_.nibrc.read();
    if (!read)
    {
        return;
    }
    const std::optional<NibrcSource> &source = read.value();
    if (!source.has_value() || !core::same_folder(source.value().path, path))
    {
        return;
    }
    const std::string &bytes = source.value().bytes;
    if (core::nibrc_wide_encoding(bytes))
    {
        return;
    }
    adopt_nibrc(overlay_nibrc(bytes));
    // 行と値は揃ったので、続く書きは `.nibrc` を書き直さない。
    settle_nibrc(bytes);
    settings_unsaved_ = !write_settings(state_.settings());
}

// `.nibrc` の行と揃った（読んで重ねた・保存で効かせた）。残りは無くなり、bytes が最後に読んだ中身。
void EditorController::settle_nibrc(const std::string &bytes)
{
    nibrc_settled_ = state_.settings();
    nibrc_pending_.clear();
    nibrc_seen_ = bytes;
    nibrc_missing_told_ = false;
}

// 控え nibrc_settled_ から変わった値と、前に書けなかった残り nibrc_pending_ を `.nibrc` の行に書く
// （ADR 0206 の決定 8・D173・D175 の (1)・#2200 の段 4）。書く直前に読んだ中身に当て、置く間に外で
// 変わったら読み直して当て直す（3 回まで）。書けなければ残りに覚え、次の書きと窓を閉じるときに当て
// 直す（決定 9）。残りを当てるのは、行の値が書けなかったときのままの物だけ。
void EditorController::rewrite_nibrc(const core::EditorSettings &settings)
{
    if (!nibrc_settled_.has_value() ||
        (nibrc_pending_.empty() && core::same_settings(nibrc_settled_.value(), settings)))
    {
        return;
    }
    const core::NibrcChange change{nibrc_settled_.value(), settings, nibrc_pending_};
    constexpr std::size_t retries = 2;
    std::size_t retried = 0;
    while (!placed_nibrc_rewrite(change, retried == retries))
    {
        ++retried;
    }
    nibrc_settled_ = settings;
}

// 1 回ぶん。外で変わったので当て直すときだけ偽（last
// なら諦めて、書けなかった扱いにする）。読めない・
// 消えた間は最後に読めた中身で、どの値が残るかだけを決める（戻れば当て直す・ファイルは作らない）。
bool EditorController::placed_nibrc_rewrite(const core::NibrcChange &change, bool last)
{
    auto source = ports_.nibrc.read().value_or(std::nullopt);
    if (source.has_value() && core::nibrc_wide_encoding(source.value().bytes))
    {
        source.reset();
    }
    if (source.has_value())
    {
        nibrc_seen_ = source.value().bytes;
        nibrc_missing_told_ = false;
    }
    auto rewrite = core::nibrc_rewritten(nibrc_seen_, change, ex_window_state(), state_.themes());
    if (std::max(rewrite.kept, rewrite.fresh) != 0)
    {
        tell_nibrc_rewrite(rewrite.kept, source.has_value());
    }
    if (rewrite.rewritten == 0)
    {
        nibrc_pending_.clear();
        return true;
    }
    const auto placed = source.has_value() ? ports_.nibrc.rewrite(source.value(), rewrite.bytes)
                                           : std::unexpected(NibrcWriteFailure::unwritable);
    if (placed)
    {
        nibrc_pending_.clear();
        nibrc_seen_ = std::move(rewrite.bytes);
        nibrc_rewritten_ = true;
        return true;
    }
    if (placed.error() == NibrcWriteFailure::changed && !last)
    {
        return false;
    }
    miss_nibrc_rewrite(rewrite, source.has_value());
    return true;
}

// 書けなかった。残りを覚え、同じ意図の中（EndSession の入口）ではもう試さない。知らせるのは今度
// 変えた値が残ったときだけで、前からの同じ残りでは出し直さない（#2487 のレビュー M2）。
void EditorController::miss_nibrc_rewrite(const core::NibrcRewrite &rewrite, bool readable)
{
    nibrc_failed_now_ = true;
    nibrc_pending_ = rewrite.pending;
    if (rewrite.fresh != 0 && readable)
    {
        nibrc_rewrite_notice_ = nibrc_kept_notice(rewrite.fresh);
    }
}

// 今度変えた値の行の知らせ。書き直せない行 kept（無ければ 0）は番号を出す。読めない（消えた）間は
// 1 回だけで、読めたら数え直す（#2487 の再レビュー L4）。
void EditorController::tell_nibrc_rewrite(std::size_t kept, bool readable)
{
    if (readable && kept != 0)
    {
        nibrc_rewrite_notice_ = nibrc_kept_notice(kept);
    }
    if (!readable && !std::exchange(nibrc_missing_told_, true))
    {
        nibrc_rewrite_notice_ = ui_notice(core::UiMessage::nibrc_rewrite_unreadable);
    }
}

core::DisplayText EditorController::nibrc_kept_notice(std::size_t line) const
{
    return ui_notice(core::UiMessage::nibrc_rewrite_kept, {std::to_string(line)});
}

// 意図の出口で、書き直しの知らせを 1 行出す（`:set` の答えは履歴に残してから置き換える）。
// `.nibrc` を Nib のタブで開いていれば、外で変わったファイルと同じ確かめを 1 回頼む（採用案 §4・
// ADR 0202: 未保存の変更が無ければ 1 回の編集で読み直し、在れば本文に触れず保存のときに聞く）。
void EditorController::settle_nibrc_rewrite()
{
    if (nibrc_rewrite_notice_.has_value())
    {
        record_message();
        state_ = state_.with_command_message(nibrc_rewrite_notice_.value());
        nibrc_rewrite_notice_.reset();
        repaint_ = true;
    }
    if (std::exchange(nibrc_rewritten_, false) && nibrc_tab_open())
    {
        request_outside_check();
    }
}

bool EditorController::nibrc_tab_open() const
{
    return std::ranges::any_of(state_.autosave_ids(),
                               [this](AutosaveId tab)
                               {
                                   const Document *const document = outside_document(tab);
                                   return document != nullptr && document->path.has_value() &&
                                          nibrc_place(document->path.value()).has_value();
                               });
}

// `:unmap` で外す割り当てを `.nibrc` の行が決めていれば、行を消さずに断る（採用案 §3.2）。
bool EditorController::refused_nibrc_unmap(const core::ExMapRequest &request)
{
    if (!nibrc_settled_.has_value())
    {
        return false;
    }
    const auto source = ports_.nibrc.read().value_or(std::nullopt);
    if (!source.has_value())
    {
        return false;
    }
    const std::size_t line = core::nibrc_mapping_line(source.value().bytes, request,
                                                      state_.settings(), ex_window_state());
    if (line == 0)
    {
        return false;
    }
    reject(ui_notice(core::UiMessage::nibrc_mapping_decided, {std::to_string(line)}));
    return true;
}
} // namespace nenenib::application
