#include "IdleWatchAdapterTests.hpp"

#include "IdleSurroundings.hpp"
#include "Win32IdleWatch.hpp"

#include <windows.h>

namespace nenenib::tests::adapters
{
void verify_idle_watch(Expect expect)
{
    nenenib::adapters::win32::Win32IdleWatch watch;
    // 試験の間は誰も触らないとは限らないので、番号は「同じ読みを 2 回したら後の方が前より小さく
    // ならない（32 bit の一周を除く）」だけを見る。値そのもの（0 か・今の時刻に近いか）は縛らない
    // （ADR 0203 §9・CI の runner のセッションは入力を持たず 0 を返し得る）。
    const auto first = watch.input_serial();
    const auto second = watch.input_serial();
    expect(second - first < 0x8000'0000U, "the last input number does not go back");
    const auto around = watch.surroundings();
    expect(around.remote == (GetSystemMetrics(SM_REMOTESESSION) != 0),
           "the remote flag follows SM_REMOTESESSION");
    SYSTEM_POWER_STATUS power{};
    const bool battery = GetSystemPowerStatus(&power) != FALSE && power.ACLineStatus == 0;
    expect(around.on_battery == battery, "only an AC line status of 0 counts as battery");
}
} // namespace nenenib::tests::adapters
