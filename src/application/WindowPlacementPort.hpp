#pragma once

#include "WindowMemory.hpp"
#include "WindowPlacementFailure.hpp"

#include <expected>

namespace nenenib::application
{
// 窓の位置と大きさの記録 window.v1 を読み書きする口（ADR 0199 の決定 1）。ファイルが無ければ
// 既定の WindowMemory{}。読むのは起動の 1 回（controller の構築）と「覚えるか」を切り替えるとき、
// 書くのは窓が閉じるとき（EndSession）と切り替えたときだけ。開く・切り替え・保存・打鍵では
// 呼ばない（verify_quiet_paths）。
class WindowPlacementPort
{
  public:
    WindowPlacementPort() = default;
    virtual ~WindowPlacementPort() = default;
    WindowPlacementPort(const WindowPlacementPort &) = delete;
    WindowPlacementPort(WindowPlacementPort &&) = delete;
    WindowPlacementPort &operator=(const WindowPlacementPort &) = delete;
    WindowPlacementPort &operator=(WindowPlacementPort &&) = delete;

    [[nodiscard]] virtual std::expected<WindowMemory, WindowPlacementFailure> read() = 0;
    [[nodiscard]] virtual std::expected<void, WindowPlacementFailure>
    write(const WindowMemory &memory) = 0;
};
} // namespace nenenib::application
