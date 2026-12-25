#pragma once

#include "TextLayoutFailure.hpp"

#include "Appearance.hpp"
#include "CompletionNoteTimer.hpp"
#include "CompositionView.hpp"
#include "DocumentView.hpp"
#include "EditMode.hpp"
#include "EditorOperation.hpp"
#include "EditorSettings.hpp"
#include "IdlePlayTimer.hpp"
#include "ImeStance.hpp"
#include "InputLinePrompt.hpp"
#include "MapTimer.hpp"
#include "OutsideQuestion.hpp"
#include "SettingsIssue.hpp"
#include "TabSweep.hpp"
#include "TabTipTimer.hpp"
#include "VimMode.hpp"
#include "WindowQuit.hpp"

#include <cstddef>
#include <optional>

namespace nenenib::application
{
// 意図を直ちに写した所有スナップショット。本文の行や描画の仕事は含まない（ADR 0084）。
struct EditorDelivery
{
    core::Appearance appearance;
    core::EditMode mode;
    core::VimMode vim_mode;
    ImeStance ime;
    // 開いている入力行の種類（frame の command_line の prompt と同じ値）。ui は構えが
    // closed_once のままでも、入力行の種類が変わったとき（Ex の確定で面が開くなど）は
    // IME を 1 度閉じる（ADR 0061 の決定 2・#635 の差し戻し 1）。
    std::optional<core::InputLinePrompt> input_line;
    std::optional<CompositionView> composition;
    std::optional<CompositionView> command_composition;
    DocumentView document;
    core::EditorSettings settings;
    std::optional<SettingsIssue> settings_failure;
    std::optional<core::DisplayText> command_message;
    bool closing;
    std::optional<std::size_t> close_request;
    std::optional<core::EditorOperation> operation_request;
    // 開いた文書に格子表示を聞く（ADR 0140 の決定 2）。close_request と同じく 1 意図の 1 回だけ
    // 立つ。ui は意図を送った結果を受ける 1 か所でこれを見て問いを出す。
    bool display_question = false;
    std::optional<TextLayoutFailure> layout_failure{};
    // 描き直しが要るか。合図（AutosaveTick / PreviewTick）が退避もプレビューの要求も出さず何も
    // 変えなかったときだけ false で、ui はそのとき無効化を積まない（ADR 0155 の追補・#813）。
    // ほかの意図は true。
    bool repaint = true;
    // Vim の `map` の待ちのタイマー（ADR 0176 の決定 4）。この意図が待ちを始めた・積み替えたら
    // start、待ちを流して空にしたら stop、変えなかったら空。
    std::optional<MapTimer> map_timer = std::nullopt;
    // タブの札の待ちのタイマー（#1789）。この意図が載せたタブを変えて待ちを始めたら start、待ちを
    // 終えた（離れた・消す意図・札を出した）ら stop、変えなかったら空。
    std::optional<TabTipTimer> tab_tip_timer = std::nullopt;
    // 起動画面の放置の合図のタイマー（ADR 0203 の決定 1）。この意図で「数える場面か」が変わったら
    // start か stop、変わらなかったら空。
    std::optional<IdlePlayTimer> idle_play_timer = std::nullopt;
    // 補完の説明の落ち着きの待ちのタイマー（#2347）。この意図が補完の面で選んでいる行を変えたら、
    // 説明を頼める行なら start（張り直し）、頼めない行で待ちを張っていたら stop、変えなかったら空。
    std::optional<CompletionNoteTimer> completion_note_timer = std::nullopt;
    // `.nibrc` のタブの検査の落ち着きの待ち（#2443・ADR 0206 の 2026-12-23 の追補）。この意図が
    // `.nibrc` のタブの本文を変えたら真で、ui は 1 回のタイマーを張り直す（偽なら何もしない・張った
    // タイマーは切れて合図 NibrcCheckTick を 1 回送る）。
    bool nibrc_check_timer = false;
    // タブのメニューの「ほかのタブを閉じる」「右のタブを閉じる」（ADR 0078 の追補 #1790）。
    // close_request と同じく 1 意図の 1 回だけ立ち、ui は意図を送った結果を受ける 1 か所でこれを
    // 見て、帯の順に 1 つずつ × と同じ閉じる流れを呼ぶ。controller はタブを閉じない。
    std::optional<TabSweep> tab_sweep = std::nullopt;
    // 保存の前の確かめが立てた問い（ADR 0202 の決定 6）。display_question と同じく 1 意図の 1 回
    // だけ立ち、ui は意図を送った結果を受ける 1 か所で announce の後に聞く。
    std::optional<OutsideQuestion> outside_question = std::nullopt;
    // Ex の `:qa` の族が窓を閉じる頼み（#2202・施主決定 D160 の 1）。close_request と同じく 1
    // 意図の 1 回だけ立ち、ui は × と同じ閉じる流れ（checked は end_window・discarding は捨てて
    // leave）で 窓を閉じる。controller はタブを閉じない（次の起動でタブが戻る）。
    std::optional<WindowQuit> window_quit = std::nullopt;
    // この意図が `.nibrc` の保存を断った知らせ（command_message と同じ文・#2472）。描画を失った後は
    // ステータスが描けないので、ui が箱で見せる。
    std::optional<core::DisplayText> nibrc_refused = std::nullopt;
};
} // namespace nenenib::application
