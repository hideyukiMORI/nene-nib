#pragma once

#include "UiMessage.hpp"

#include <cstdint>
#include <optional>
#include <utility>

namespace nenenib::application
{
// 答えを待っている格子表示の問い（DisplayInquiry の waiting と raised）が、何から立ったか
// （ADR 0202 の追補 8・#2554）。opening は開いた本文、reload は使う人が頼んだ読み直し、
// outside_reload は聞かずの読み直し（autoread）。答えは使う人の操作として読み直しの知らせを
// 消すので、答えた後に同じ文を置き直す。待っていない段階では必ず opening。閉じた集合（CPP-002）。
enum class DisplayInquiryCause : std::uint8_t
{
    opening,
    reload,
    outside_reload
};

// 読み直したときに出し、問いに答えた後に置き直す知らせ。開いただけなら無い。
[[nodiscard]] constexpr std::optional<core::UiMessage>
reload_notice_of(DisplayInquiryCause cause) noexcept
{
    switch (cause)
    {
    case DisplayInquiryCause::opening:
        return std::nullopt;
    case DisplayInquiryCause::reload:
        return core::UiMessage::notice_reloaded;
    case DisplayInquiryCause::outside_reload:
        return core::UiMessage::notice_outside_reloaded;
    }
    std::unreachable();
}
} // namespace nenenib::application
