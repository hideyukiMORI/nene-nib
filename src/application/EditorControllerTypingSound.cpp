// タイプライターの音（ADR 0211・#2249 ）。使う人が打った鍵で本文か変換中の字が変わったときに
// 合図を覚え、窓が frame を出した後に play_typing_sounds が鳴らす。設定がオフか、このビルドに音が
// 入っていなければ typing_sound_ は空で、どの入口も真偽 1 つの読みで抜けて port を呼ばない。
#include "EditorController.hpp"

#include "EditMode.hpp"
#include "EditorState.hpp"
#include "KeyPress.hpp"
#include "TypedVimSound.hpp"
#include "TypingSound.hpp"
#include "TypingSoundCue.hpp"
#include "TypingSoundCues.hpp"
#include "TypingSoundKind.hpp"
#include "TypingSoundMaterial.hpp"
#include "TypingSoundState.hpp"
#include "TypingSounds.hpp"
#include "UiMessage.hpp"
#include "VimKey.hpp"
#include "VimMode.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::application
{
namespace
{
// 打った鍵が合図の名前どおりに本文を変えたか。字は改訂番号（'smartindent' の `}` は本文が縮むことも
// ある）、消しは長さ、改行は行の数で見る（補完の確定の Enter と、文書の頭の Backspace
// は変えない）。
[[nodiscard]] bool landed(const TypedVimSound &typed, const EditorState &state)
{
    switch (typed.cue)
    {
    case core::TypingSoundCue::key:
        return state.history().revision() != typed.revision;
    case core::TypingSoundCue::erase:
        return state.text().size_bytes() < typed.bytes;
    case core::TypingSoundCue::line_break:
        return state.text().line_count() > typed.lines;
    }
    std::unreachable();
}
} // namespace

void EditorController::hold_key(KeyPress press, std::uint32_t pressed_at) noexcept
{
    zen_escape_repeated_ = press == KeyPress::repeated_escape;
    key_repeated_ = press != KeyPress::first;
    key_pressed_at_ = pressed_at;
}

// 設定を状態に写した所（起動と adopt_settings）だけが呼ぶ。`features=` の名前の列を読むのはここだけ
// で、打鍵の道は typing_watched_ と typing_sound_ を読む。
void EditorController::sync_typing_sound()
{
    auto wanted = core::typewriter_sound_of(state_.settings());
    if (typing_sound_material_ == core::TypingSoundMaterial::absent)
    {
        wanted.reset();
    }
    typing_watched_ = wanted.has_value() || state_.settings().caret_sparks;
    if (wanted == typing_sound_)
    {
        return;
    }
    typing_sound_ = wanted;
    typing_cues_ = TypingSoundCues{};
    typing_sounded_at_.reset();
    typing_sound_introduced_.reset();
    if (!first_frame_presented_)
    {
        return;
    }
    if (!wanted.has_value())
    {
        ports_.typing_sound.release();
        return;
    }
    prepare_typing_sound();
}

void EditorController::prepare_typing_sound()
{
    if (typing_sound_.has_value())
    {
        typing_sound_answer_ = ports_.typing_sound.prepare(typing_sound_.value());
    }
}

// 設定を写した後に呼ぶ。準備は sync_typing_sound がもう頼んでいるので、答えの待ちを立てるだけ。
void EditorController::introduce_typing_sound(std::optional<core::TypingSoundKind> before) noexcept
{
    if (typing_sound_.has_value() && first_frame_presented_ && before != typing_sound_)
    {
        typing_sound_introduced_ = before.has_value();
    }
}

void EditorController::collect_typing_sound()
{
    if (!typing_sound_.has_value())
    {
        return;
    }
    const auto answer = ports_.typing_sound.collect();
    if (!answer.has_value())
    {
        return;
    }
    typing_sound_answer_ = answer.value();
    const auto introduced = std::exchange(typing_sound_introduced_, std::nullopt);
    if (!introduced.has_value())
    {
        return;
    }
    if (typing_sound_answer_ != TypingSoundState::ready)
    {
        state_ =
            state_.with_command_message(ui_notice(core::UiMessage::notice_typing_sound_unheard));
        return;
    }
    if (introduced.value())
    {
        play_typing_sound({core::TypingSoundCue::key, 0});
    }
}

// 鳴らせない状態のときは、前の合図の後に鳴らしたい打鍵があった場合だけ 1 回作り直す。
void EditorController::rest_typing_sound()
{
    if (!typing_sound_.has_value())
    {
        return;
    }
    const bool asked = std::exchange(typing_sound_asked_, false);
    const bool lost = typing_sound_answer_ == TypingSoundState::no_device ||
                      typing_sound_answer_ == TypingSoundState::failed;
    if (!lost)
    {
        ports_.typing_sound.rest();
        return;
    }
    if (asked)
    {
        prepare_typing_sound();
    }
}

void EditorController::cue_typing_sound(core::TypingSoundCue cue) noexcept
{
    if (!typing_sound_.has_value())
    {
        return;
    }
    // 押しっぱなしの繰り返しは、間を空けて鳴らす（D191）。
    if (key_repeated_ && !core::held_typing_sound_due(cue, key_pressed_at_, typing_sounded_at_))
    {
        return;
    }
    switch (cue)
    {
    case core::TypingSoundCue::key:
        typing_cues_.key = true;
        typing_sounded_at_ = key_pressed_at_;
        return;
    case core::TypingSoundCue::erase:
        typing_cues_.erase = true;
        typing_sounded_at_ = key_pressed_at_;
        return;
    case core::TypingSoundCue::line_break:
        typing_cues_.line_break = true;
        return;
    }
    std::unreachable();
}

std::optional<TypedVimSound> EditorController::watched_vim_sound(const core::VimKey &key) const
{
    const auto cue = typing_sound_.has_value() ? core::vim_typing_cue(key) : std::nullopt;
    if (!cue.has_value())
    {
        return std::nullopt;
    }
    return TypedVimSound{cue.value(), state_.history().revision(), state_.text().size_bytes(),
                         state_.text().line_count()};
}

void EditorController::cue_vim_sound()
{
    const auto typed = std::exchange(typed_sound_, std::nullopt);
    if (typed.has_value() && state_.mode() == core::EditMode::vim &&
        state_.vim().mode == core::VimMode::insert && landed(typed.value(), state_))
    {
        cue_typing_sound(typed.value().cue);
    }
}

void EditorController::play_typing_sounds()
{
    // 窓は frame ごとに呼ぶ。オフなら真偽 1 つの読みだけ。
    if (!typing_sound_.has_value())
    {
        return;
    }
    const TypingSoundCues cues = std::exchange(typing_cues_, TypingSoundCues{});
    if (cues.key)
    {
        typing_variant_ = core::typing_sound_variant(core::TypingSoundCue::key,
                                                     ++typing_sound_serial_, typing_variant_);
        play_typing_sound({core::TypingSoundCue::key, typing_variant_.value()});
    }
    if (cues.erase)
    {
        play_typing_sound({core::TypingSoundCue::erase, 0});
    }
    if (cues.line_break)
    {
        play_typing_sound({core::TypingSoundCue::line_break, 0});
    }
}

void EditorController::play_typing_sound(core::TypingSound sound)
{
    typing_sound_asked_ = true;
    typing_sound_answer_ = ports_.typing_sound.play(sound);
}
} // namespace nenenib::application
