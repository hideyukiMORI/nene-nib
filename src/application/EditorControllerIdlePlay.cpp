// 起動画面を放置したときの遊びの演出（ADR 0203 の決定 1〜5・#2205）。放置を数えるのは ui の 30 秒の
// 合図 IdlePlayTick だけで、打鍵とマウスの動きの道では数え直さない（OS の最後の入力の番号を合図が
// 運ぶ）。止めるのは入口の 1 か所（使う人の操作の意図）と合図（番号が変わった・gate が open
// でない・ 場面でない）。意図はそのまま今の道へ流す（鍵は起動画面で打ったのと同じに働く）。絵は
// core の純関数で renderer が作り、ここは種と経過と止めた時点を覚えるだけ。時計・乱数・OS
// に触れない（ARC-007）。
#include "EditorController.hpp"
#include "EditorControllerDetail.hpp"

#include "EditorFeature.hpp"
#include "FeatureCosts.hpp"
#include "IdlePlay.hpp"
#include "IdlePlayChoice.hpp"
#include "IdlePlayKind.hpp"
#include "IdleWait.hpp"
#include "IdleWatch.hpp"
#include "SplitLayout.hpp"

#include <cstdint>
#include <optional>

namespace nenenib::application
{
bool EditorController::idle_play_running() const noexcept
{
    return idle_play_.has_value();
}

// 決定 1・2。場面でない・gate が open でない・番号が変わったなら数え直し、最中なら止める。番号が
// 10 回変わらなければ始める（戻りの途中なら新しい回に替える）。何も変えない合図は描き直さない。
void EditorController::accept(const IdlePlayTick &intent)
{
    repaint_ = false;
    const auto step = core::idle_wait_followed(
        idle_wait_, core::IdleWatch{intent.input, intent.gate, idle_ground_});
    idle_wait_ = step.wait;
    // 隠れた・電池・全画面・リモート・動きを切った・場面でないなら戻りを待たずに消す（隠れた窓には
    // 動きの合図が来ず、戻りの経過が進まない）。
    if (idle_play_.has_value() && (intent.gate != core::IdlePlayGate::open || !idle_ground_))
    {
        idle_play_.reset();
        repaint_ = true;
        return;
    }
    if (step.wait.quiet == 0)
    {
        if (idle_play_.has_value() && !idle_play_.value().left_at.has_value())
        {
            leave_idle_play();
            repaint_ = true;
        }
        return;
    }
    if (step.reached && (!idle_play_.has_value() || idle_play_.value().left_at.has_value()))
    {
        begin_idle_play(intent.input);
        repaint_ = true;
    }
}

// 決定 3。種は始めた合図の入力の番号と始まりの番号を混ぜる（core も application も時計と乱数を読ま
// ない）。案はオンの案の集合から種で選び、前の回と同じ案を続けない（段 2・決定 7.1）。オンの案が
// 無ければ始めない（数える場面が先に外すので、ここへは来ない）。
void EditorController::begin_idle_play(std::uint32_t input)
{
    const std::uint32_t serial = idle_play_serial_ + 1U;
    const std::uint32_t seed = core::idle_play_seed(input, serial);
    const auto kinds = core::idle_play_kinds(state_.settings());
    const auto kind = core::idle_play_kind_chosen(kinds, seed, idle_last_kind_);
    if (!kind.has_value())
    {
        return;
    }
    idle_play_serial_ = serial;
    idle_last_kind_ = kind;
    idle_play_ = core::IdlePlayRun{kind.value(), seed, serial, 0, std::nullopt};
}

// 止めた時点を覚え、放置を 0 から数え直す（番号を忘れ、次の合図を新しい番号として数える・次は
// 5 分後・採用案 §2.4）。戻りの途中なら止めた時点は動かさない。
void EditorController::leave_idle_play() noexcept
{
    idle_wait_ = core::IdleWait{};
    if (!idle_play_.has_value() || idle_play_.value().left_at.has_value())
    {
        return;
    }
    idle_play_.value().left_at = idle_play_.value().elapsed;
}

// 決定 5。入口の 1 か所。演出が出ていなければ欄を 1 つ読むだけで抜ける。合図では止めない（どちらの
// 側かを決めるのは is_signal の 1 本）。
void EditorController::settle_idle_play_before(const EditorIntent &intent)
{
    if (idle_play_.has_value() && !detail::is_signal(intent))
    {
        leave_idle_play();
    }
}

// 決定 3 の「数える場面」。起動画面が出ていることは呼び手（settle_start_screen の
// shown）が先に見る。 Ctrl+P の面・設定の面・右クリックのメニューが閉じている間だけ。段 1 は split
// の間は数えない（設計 席の裁定 2026-12-07）。オンの案が 1 つも無ければ、idleplay
// がオンでも数えない （決定 7.1 の「3 つともオフなら始めない」をタイマーの頼みごと外す・段 2）。
bool EditorController::idle_play_ground() const noexcept
{
    return !command_palette_active() && !settings_open() && !context_menu_.has_value() &&
           state_.split().layout == core::SplitLayout::none &&
           core::feature_enabled(state_.settings(), core::EditorFeature::idle_play) &&
           core::idle_play_any_kind(state_.settings());
}

// 決定 1。意図の出口（settle_start_screen）の 1 か所。起動画面が出ていない間は shown が偽で、設定を
// 読まずに比べ 1 つで抜ける。場面が変わったときだけタイマーを頼み、放置を数え直す。場面でなくなった
// ら演出は戻りを待たずに消す（起動画面そのものが出ていない・面が開いた）。
void EditorController::settle_idle_play(bool shown)
{
    const bool ground = shown && idle_play_ground();
    if (ground == idle_ground_)
    {
        idle_play_timer_.reset();
        return;
    }
    idle_ground_ = ground;
    idle_play_timer_ = ground ? IdlePlayTimer::start : IdlePlayTimer::stop;
    idle_wait_ = core::IdleWait{};
    if (!ground)
    {
        idle_play_.reset();
    }
}

// 決定 3・6。動きの合図の番号が今の回のときだけ経過を置く。止めてから idle_play_leave_frames を
// 過ぎたら消す（frame に載らなくなり、窓は動きのタイマーを外す）。
void EditorController::follow_idle_play(core::CaretMotionClock play)
{
    if (!idle_play_.has_value() || play.generation != idle_play_.value().serial)
    {
        return;
    }
    auto &run = idle_play_.value();
    run.elapsed = play.elapsed;
    if (run.left_at.has_value() &&
        core::idle_play_frame(run.elapsed) >=
            core::idle_play_frame(run.left_at.value()) + core::idle_play_leave_frames)
    {
        idle_play_.reset();
    }
}

std::optional<core::IdlePlayView> EditorController::idle_play_view() const
{
    if (!idle_play_.has_value())
    {
        return std::nullopt;
    }
    const auto &run = idle_play_.value();
    std::optional<std::uint32_t> left_frame;
    if (run.left_at.has_value())
    {
        left_frame = core::idle_play_frame(run.left_at.value());
    }
    return core::IdlePlayView{run.kind, run.seed, run.serial, core::idle_play_frame(run.elapsed),
                              left_frame};
}
} // namespace nenenib::application
