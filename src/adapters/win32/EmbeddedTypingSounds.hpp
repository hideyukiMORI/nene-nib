#pragma once

#include "TypingSoundKind.hpp"
#include "TypingSoundWaves.hpp"

#include <optional>

namespace nenenib::adapters::win32
{
// exe に埋めた音（TypingSounds.rc の RCDATA・ADR 0211 の決定 7）のうち、種類 1 つぶんを読む。
// TypingSoundSource に渡し、worker の準備の仕事だけが呼ぶ。返すバイト列は写しではなく exe の中を
// 指し、process の終わりまで動かない。1 つでも見つからなければ値なし。
[[nodiscard]] std::optional<TypingSoundWaves> embedded_typing_sounds(core::TypingSoundKind kind);
} // namespace nenenib::adapters::win32
