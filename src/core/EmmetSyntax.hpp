#pragma once

#include <cstdint>

namespace nenenib::core
{
// Emmet の省略記法を展開する出力の形（ADR 0201 の決定 3）。HTML・PHP・Markdown の文書は html、XML
// の文書は xml（空要素を `<br/>` で閉じる。上流の emmet の syntax `xml` の selfClosingStyle と同
// じ）。
enum class EmmetSyntax : std::uint8_t
{
    html,
    xml
};
} // namespace nenenib::core
