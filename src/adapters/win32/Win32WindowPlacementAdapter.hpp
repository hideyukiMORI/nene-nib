#pragma once

#include "FilePath.hpp"
#include "FilePort.hpp"
#include "WindowPlacementPort.hpp"

#include <expected>

namespace nenenib::adapters::win32
{
// 窓の位置と大きさの記録の置き場（ADR 0199 の決定 1）。設定と同じ親の window.v1。
[[nodiscard]] std::expected<core::FilePath, application::WindowPlacementFailure>
local_window_placement_path();

// window.v1 を FilePort で読み書きする（一時ファイルの道は FilePort の write の 1 本・ADR 0135）。
// ファイルが無ければ既定の WindowMemory{}。lock は持たない（最後に閉じた窓の記録が残る・決定 8）。
class Win32WindowPlacementAdapter final : public application::WindowPlacementPort
{
  public:
    Win32WindowPlacementAdapter(
        application::FilePort &files,
        std::expected<core::FilePath, application::WindowPlacementFailure> path);
    [[nodiscard]] std::expected<application::WindowMemory, application::WindowPlacementFailure>
    read() override;
    [[nodiscard]] std::expected<void, application::WindowPlacementFailure>
    write(const application::WindowMemory &memory) override;

  private:
    application::FilePort &files_;
    std::expected<core::FilePath, application::WindowPlacementFailure> path_;
};
} // namespace nenenib::adapters::win32
