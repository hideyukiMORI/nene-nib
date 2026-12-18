#pragma once

#include "FilePath.hpp"
#include "NibrcFailure.hpp"
#include "NibrcPort.hpp"
#include "NibrcSource.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <utility>

namespace nenenib::tests
{
// `.nibrc` の口の替え玉（ADR 0206 の決定 2・#2373）。ファイルに触れない。読んだ回数を数え、read が
// 返す答えを先に仕込める（既定はファイルが無い）。
class ScriptedNibrc final : public nenenib::application::NibrcPort
{
  public:
    using Answer = std::expected<std::optional<nenenib::application::NibrcSource>,
                                 nenenib::application::NibrcFailure>;

    [[nodiscard]] Answer read() override
    {
        ++reads_;
        return answer_;
    }

    // read が返すバイト列を置く（経路は直下の `.nibrc`）。
    void serve(std::string bytes)
    {
        answer_ = nenenib::application::NibrcSource{
            nenenib::core::FilePath::parse("C:\\Users\\nib\\.nibrc").value(), std::move(bytes)};
    }
    void refuse(nenenib::application::NibrcFailure failure)
    {
        answer_ = std::unexpected(failure);
    }
    [[nodiscard]] std::size_t reads() const noexcept
    {
        return reads_;
    }

  private:
    Answer answer_ = std::optional<nenenib::application::NibrcSource>{};
    std::size_t reads_ = 0;
};
} // namespace nenenib::tests
