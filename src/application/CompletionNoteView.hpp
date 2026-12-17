#pragma once

#include <string>

namespace nenenib::application
{
// 補完の面の説明の欄の表示値（#2337・D176 の (1)）。選んでいる行の detail（署名）と documentation
// （説明の平文）で、どちらかがあるときだけ frame に載る（無い行では欄を出さない）。訳さない。
struct CompletionNoteView
{
    std::string detail;
    std::string documentation;
};
} // namespace nenenib::application
