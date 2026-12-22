#pragma once

#include <cstdint>

namespace nenenib::application
{
// 文書の診断の出どころ（#2443・ADR 0206 の決定 6・ADR 0161 の部品を 2 つの出どころが使う）。文書の
// 値で、診断の列と一緒に置き、脇に置いても保つ。language_server は言語サーバーが届けた診断（開いた
// 文書・新しいタブの既定）、nibrc は `.nibrc` のタブを controller が core の検査 1 本で作った診断。
// `.nibrc` の診断を持つ文書には言語サーバーの診断を置かない（部品の中で出どころを混ぜない）。
enum class DiagnosticsOrigin : std::uint8_t
{
    language_server,
    nibrc
};
} // namespace nenenib::application
