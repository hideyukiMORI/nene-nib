#pragma once

#include <combaseapi.h>
#include <windows.h>

namespace nenenib::adapters::win32
{
// COM のマルチスレッドの部屋（MTA）を保つ印（ADR 0211 の決定 3・段 S0 の実測）。engine は仕事の後も
// 生きるので、worker のスレッドの CoInitializeEx に頼らない。放すのは別のスレッドでもよく、同じ
// worker のほかの仕事の STA の初期化を妨げない。
class MtaUsage final
{
  public:
    MtaUsage() noexcept : result_(CoIncrementMTAUsage(&cookie_)) {}
    ~MtaUsage()
    {
        if (SUCCEEDED(result_))
        {
            static_cast<void>(CoDecrementMTAUsage(cookie_));
        }
    }
    MtaUsage(const MtaUsage &) = delete;
    MtaUsage(MtaUsage &&) = delete;
    MtaUsage &operator=(const MtaUsage &) = delete;
    MtaUsage &operator=(MtaUsage &&) = delete;

    [[nodiscard]] HRESULT result() const noexcept
    {
        return result_;
    }

  private:
    CO_MTA_USAGE_COOKIE cookie_ = nullptr;
    HRESULT result_;
};
} // namespace nenenib::adapters::win32
