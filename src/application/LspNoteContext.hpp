#pragma once

#include "JsonValue.hpp"

#include <cstdint>
#include <memory>

namespace nenenib::application
{
// 補完の面で選んでいる行の説明を引く `completionItem/resolve` の文脈（#2347・ADR 0200 の
// 2026-12-17 の追補）。確定の時の resolve（段 R1）は文脈なし（monostate）で、答えを待つ列の中で
// 2 つを分けるのはこの文脈だけ。session は頼んだ面の通し番号、item は頼んだ候補の項目の JSON
// （候補の resolve_item と同じ物）。答えは同じ面の、同じ item を持つ候補にだけ足す（列の世代の
// 比べ: 答えが新しくなって候補の列を作り直せば item も新しく、どの候補とも合わずに捨てる。頼みが
// item を持っている間は番地が使い回されない）。公開 aggregate（CPP-003）。
struct LspNoteContext
{
    std::uint64_t session;
    std::shared_ptr<const core::JsonValue> item;
};
} // namespace nenenib::application
