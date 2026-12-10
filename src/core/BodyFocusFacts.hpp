#pragma once

namespace nenenib::core
{
// 本文から焦点を取る物がそれぞれ開いているか（ADR 0148 の 2026-12-10 の追補の決定 2・#2233）。
// input_line は入力行（`:` `/` など）、explorer は焦点の在るエクスプローラーの面（見えているだけ
// なら偽）、command_palette は Ctrl+P の面、settings_panel は設定の面。焦点を取る面を足すときは
// ここに 1 欄足す（core の試験が欄の数を数えていて落ちる）。公開 aggregate（CPP-003）。
struct BodyFocusFacts
{
    bool input_line = false;
    bool explorer = false;
    bool command_palette = false;
    bool settings_panel = false;
};

// 本文に焦点が在るか（操作中の枠の線を引くか）。どれも開いていないときだけ真。ui は frame から
// facts を写すだけで、ここで決める。
[[nodiscard]] bool body_holds_focus(const BodyFocusFacts &facts) noexcept;
} // namespace nenenib::core
