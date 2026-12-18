#pragma once

#include <cstdint>

namespace nenenib::ui::win32
{
// 窓を作り終える道の、最初の frame の後の 1 段（ADR 0206 の決定 3・#2373）。順は opening_steps が
// 決め、ui の EditorWindow::initialize が 1 段ずつ写す。値が増えたら写す側の `switch` が落ちる
// （CPP-002）。
enum class OpeningStep : std::uint8_t
{
    // `.nibrc` を 1 回読む合図 ReadNibrc を送る（ADR 0206 の決定 3）。
    read_nibrc,
    // 題名を起動引数の文書に合わせる（ADR 0010 の決定 13）。
    update_title,
    // 起動引数の開けなかった理由と設定の知らせ（ADR 0010 の決定 9）。失敗の箱はモーダルで、出れば
    // その間に OS の列の窓メッセージ（打った鍵）を回す。
    announce,
    // 巨大な行の格子表示の問い（ADR 0140 の決定 2）。箱はモーダル（announce と同じ）。
    ask_display,
    // 自動退避・言語サーバーなどの合図のタイマーを立てる。
    start_timers,
    // 自動退避の起動の問いを窓のループに積む（ADR 0137 の決定 6）。
    post_autosave_question
};
} // namespace nenenib::ui::win32
