#pragma once

#include "JsonValue.hpp"

#include <memory>
#include <string>

namespace nenenib::application
{
// 補完の面で選んだ行の説明の resolve に届いた答え 1 つ（#2347・ADR 0200 の 2026-12-17 の追補）。
// item は頼んだ候補の項目の JSON（候補の resolve_item と同じ物・列の世代の比べ）、detail は答えの
// `detail`（説明の欄にだけ使い、面の行の右の補足と面の幅には使わない・誤りの答えは空）、used は
// 確定がこの答えの追加の編集を使うこと（候補に移してあり、確定で resolve を頼み直さない・誤りの
// 答え・スイッチ autoimport のオフ・Vim の engine の面では偽で、確定はいつもどおり頼む）。
// 答えがある行は面が開いている間、説明を頼み直さない。公開 aggregate（CPP-003）。
struct CompletionNoteAnswer
{
    std::shared_ptr<const core::JsonValue> item;
    std::string detail;
    bool used;
};
} // namespace nenenib::application
