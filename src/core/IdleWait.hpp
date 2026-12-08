#pragma once

#include <cstdint>
#include <optional>

namespace nenenib::core
{
// 放置の数え（ADR 0203 の決定 1）。input は最後に見た OS の入力の番号（等しいかだけで比べる・
// 無いのは数え直した直後で、次の合図はどの番号でも新しい番号として 0 から数える）、quiet はその
// 番号が変わらなかった合図の回数（始めるのに要る回数で止まる）。controller の覚え。公開
// aggregate（CPP-003）。
struct IdleWait
{
    std::optional<std::uint32_t> input;
    std::uint16_t quiet = 0;
};
} // namespace nenenib::core
