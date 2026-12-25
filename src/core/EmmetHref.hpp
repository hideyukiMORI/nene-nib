#pragma once

#include <string>
#include <string_view>

namespace nenenib::core
{
// 包む文字 text から作る `a` の href（ADR 0201 の 2026-12-25 の追補・#2473）。上流の emmet 2.4.11
// の insertHref と同じ線で、URL（`http://` `https://` `ftp://` `file://` `//` か `www.` `ftp.`
// で始まり 半角の空白を含まない）はそのまま（印の無い `www.` は `http://` を足す）、メールは
// `mailto:` を足す。 どちらでもなければ空。英字の大小は上流と同じく小文字だけを読む。
[[nodiscard]] std::string emmet_href(std::string_view text);
} // namespace nenenib::core
