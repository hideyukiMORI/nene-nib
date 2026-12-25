#pragma once

namespace nenenib::ui::win32
{
// frame を画面に出した後の順（ADR 0211 の決定 4）。節目と変換の候補の窓と最初の frame の合図を先に
// 済ませ（音の費用を key-to-frame の区間に入れない）、打鍵の音を鳴らし、残りの後始末をする。
// 鳴らす呼び出しをこの関数の中に置き、試験（nib_window_tests --typing-sound）が替え玉の controller
// で 回数と順を見る。描けなかった frame では呼ばない（合図は次の frame まで残る）。
template <typename Controller, typename Before, typename After>
void sound_after_frame(Controller &controller, const Before &before, const After &after)
{
    before();
    controller.play_typing_sounds();
    after();
}
} // namespace nenenib::ui::win32
