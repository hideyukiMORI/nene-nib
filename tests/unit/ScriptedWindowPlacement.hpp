#pragma once

#include "WindowMemory.hpp"
#include "WindowPlacementFailure.hpp"
#include "WindowPlacementPort.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <utility>

namespace nenenib::tests
{
using WindowMemoryReading = std::expected<nenenib::application::WindowMemory,
                                             nenenib::application::WindowPlacementFailure>;

// 窓の位置と大きさの記録（window.v1）の替え玉（ADR 0199 の決定 1）。仕込んだ読みを返し、書かれた
// 値は次の読みが返す（本物のファイルと同じ往復）。読みと書きの回数を数え、書きの失敗を仕込める。
class ScriptedWindowPlacement final : public nenenib::application::WindowPlacementPort
{
  public:
    explicit ScriptedWindowPlacement(
        WindowMemoryReading reading = nenenib::application::WindowMemory{})
        : reading_(std::move(reading))
    {
    }

    [[nodiscard]] WindowMemoryReading read() override
    {
        ++reads_;
        return reading_;
    }

    [[nodiscard]] std::expected<void, nenenib::application::WindowPlacementFailure>
    write(const nenenib::application::WindowMemory &memory) override
    {
        ++writes_;
        if (failure_.has_value())
        {
            return std::unexpected(failure_.value());
        }
        written_ = memory;
        reading_ = memory;
        return {};
    }

    [[nodiscard]] std::size_t reads() const noexcept
    {
        return reads_;
    }
    [[nodiscard]] std::size_t writes() const noexcept
    {
        return writes_;
    }
    // 読みと書きの和（静かな道の契約 verify_quiet_paths）。
    [[nodiscard]] std::size_t touches() const noexcept
    {
        return reads_ + writes_;
    }
    [[nodiscard]] const std::optional<nenenib::application::WindowMemory> &
    written() const noexcept
    {
        return written_;
    }
    // 次からの読みが返す値を仕込む（読みも書きも数えない）。
    void serve(WindowMemoryReading reading)
    {
        reading_ = std::move(reading);
    }
    void fail(std::optional<nenenib::application::WindowPlacementFailure> failure)
    {
        failure_ = failure;
    }

  private:
    WindowMemoryReading reading_;
    std::size_t reads_ = 0;
    std::size_t writes_ = 0;
    std::optional<nenenib::application::WindowMemory> written_;
    std::optional<nenenib::application::WindowPlacementFailure> failure_;
};
} // namespace nenenib::tests
