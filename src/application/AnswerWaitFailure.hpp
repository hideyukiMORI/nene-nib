#pragma once

#include <cstdint>

namespace nenenib::application
{
// LanguageServerPort::await_answer が答えを引き取れなかった理由（#2270・ADR 0200 の 2026-12-16 の
// 追補）。timed_out は待ちの予算を使い切った（子はまだ居る・呼ぶ側が `$/cancelRequest` を送る）、
// ended は子が終わった・送れない・席に子が居ない（取り消しを送らない・終わりは次の collect で
// 届く）。
enum class AnswerWaitFailure : std::uint8_t
{
    timed_out,
    ended
};
} // namespace nenenib::application
