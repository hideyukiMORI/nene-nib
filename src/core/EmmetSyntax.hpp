#pragma once

#include <cstdint>

namespace nenenib::core
{
// Emmet の省略記法を展開する出力の形（ADR 0201 の決定 3）。HTML・PHP・Markdown の文書は html、XML
// の文書は xml（空要素を `<br/>` で閉じる。上流の emmet の syntax `xml` の selfClosingStyle と同
// じ）。Vue・Svelte の文書は html。`.jsx` `.tsx` の文書は jsx（#2321 の段 2f・上流の syntax
// `jsx`: `class` → `className`・`for` → `htmlFor`・`..a` → `styleName={styles.a}`・`.{式}`
// `#{式}`・大文字で始まる部品の名前 `Foo.Bar`。空要素は VS Code が jsx に渡す selfClosingStyle
// `xhtml` の `<br />`）。
enum class EmmetSyntax : std::uint8_t
{
    html,
    xml,
    jsx
};
} // namespace nenenib::core
