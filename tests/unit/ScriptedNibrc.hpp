#pragma once

#include "FilePath.hpp"
#include "NibrcFailure.hpp"
#include "NibrcPort.hpp"
#include "NibrcSource.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// `.nibrc` の口の替え玉（ADR 0206 の決定 2・#2373）。ファイルに触れない。読んだ回数を数え、read が
// 返す答えを先に仕込める（既定はファイルが無い）。置き場の列（places）と開く置き場（found）は
// #2443 の段 3a のための物で、既定は置き場が無い（USERPROFILE が分からない起動と同じ）。found は
// 置いた置き場のうち先に「在る」と印した物で、呼んだ回数も数える。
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

    [[nodiscard]] std::span<const nenenib::core::FilePath> places() const noexcept override
    {
        return places_;
    }

    [[nodiscard]] std::optional<nenenib::core::FilePath> found() override
    {
        ++finds_;
        for (std::size_t index = 0; index < places_.size(); ++index)
        {
            if (present_.at(index))
            {
                return places_.at(index);
            }
        }
        return std::nullopt;
    }

    // read が返すバイト列を置く（経路は直下の `.nibrc`）。
    void serve(std::string bytes)
    {
        answer_ = nenenib::application::NibrcSource{
            nenenib::core::FilePath::parse("C:\\Users\\nib\\.nibrc").value(), std::move(bytes)};
    }
    // 置き場の 2 つ（直下と `.config\nib\nibrc`）を置き、それぞれ在るかを印す（#2443）。
    void place(bool direct, bool nested)
    {
        places_ = {nenenib::core::FilePath::parse("C:\\Users\\nib\\.nibrc").value(),
                   nenenib::core::FilePath::parse("C:\\Users\\nib\\.config\\nib\\nibrc").value()};
        present_ = {direct, nested};
    }
    [[nodiscard]] std::size_t finds() const noexcept
    {
        return finds_;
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
    std::vector<nenenib::core::FilePath> places_;
    std::vector<bool> present_;
    std::size_t finds_ = 0;
};
} // namespace nenenib::tests
