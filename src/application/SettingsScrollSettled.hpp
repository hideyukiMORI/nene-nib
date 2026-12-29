#pragma once

#include <cstdint>

namespace nenenib::application
{
// 設定の面の配置が変わり、ui が焦点の行を見える所に保つ送りで描いた答え（#2523）。top は描いた
// 送り（物理画素・ScrollSettings と同じ単位）。ui は描いた後に、寄せたときだけ 1 回送る。面が
// 開いていなければ何もしない。使う人の操作ではないので is_signal の 1 本に載り（ホイールと焦点の
// 追従の ScrollSettings は載らない）、歩き・知らせ・変換・Vim の待ちを動かさない。
struct SettingsScrollSettled
{
    std::int32_t top;
};
} // namespace nenenib::application
