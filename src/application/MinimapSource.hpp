#pragma once

#include "AutosaveId.hpp"
#include "Language.hpp"
#include "TabStop.hpp"

namespace nenenib::application
{
// ミニマップの窓の行を読む文書（ADR 0171 の決定 3・4）。tab は文書の退避番号、language は言語、
// lexing は字句器へ通すか（字句器を持つ言語で `:syntax on`）。stop は文書の Tab の幅（塊の桁が
// 変わる・#2463）。覚えはこの 4 つが同じときだけ続ける。
// どの欄も単独で妥当な値なので公開 aggregate。
struct MinimapSource
{
    AutosaveId tab;
    core::Language language;
    bool lexing;
    core::TabStop stop;
};

[[nodiscard]] constexpr bool operator==(const MinimapSource &left,
                                        const MinimapSource &right) noexcept
{
    return left.tab == right.tab && left.language == right.language &&
           left.lexing == right.lexing && left.stop == right.stop;
}
} // namespace nenenib::application
