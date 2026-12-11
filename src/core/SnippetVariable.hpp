#pragma once

#include <string>
#include <string_view>

namespace nenenib::core
{
// スニペットの変数 1 つの値（ADR 0205 の決定 6）。name は `TM_FILENAME` などの名前、value は入れる
// 字（印の文法を通さずそのまま入る）。値が空の変数は「値の無い変数」と同じに読む（`${NAME:x}` は
// 既定の字 x）。公開 aggregate（CPP-003）。
struct SnippetVariable
{
    std::string_view name;
    std::string value;
};
} // namespace nenenib::core
