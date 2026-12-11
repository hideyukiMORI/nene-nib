#pragma once

#include <cstdint>

namespace nenenib::application
{
// 補完の面を何で開いたか（start_completion の 1 か所が読む）。by_hand は使う人が呼んだ面（操作
// 「補完」・ADR 0190 の決定 5）、trigger は `triggerCharacters` の 1 つを打った自動の面（D109）、
// word_start は名前の打ち始めの自動の面（ADR 0200 の決定 7・段 2・#2257）。自動の面の 2 つは同じ形
// （選ばずに出す・D110 の鍵）で、違うのは要求の `triggerKind`（trigger は TriggerCharacter、ほかは
// Invoked）と、打った語と同じ綴りの候補 1 つだけなら出さない規則（word_start だけ）。
enum class CompletionOpening : std::uint8_t
{
    by_hand,
    trigger,
    word_start
};
} // namespace nenenib::application
