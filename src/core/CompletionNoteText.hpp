#pragma once

#include "OffsetRange.hpp"
#include "PreviewCodeColor.hpp"

#include <string>
#include <vector>

namespace nenenib::core
{
// 補完の説明の欄に出す字の列（#2337）。面で選んでいる行が変わったときに completion_note_text が
// その 1 件だけ作り、controller が覚えて面へ参照で渡す（frame
// ごとに作り直さない・写さない）。signature は項目の `detail`（上限で切った 形）、signature_colors
// はそれを今の文書の言語の字句器で読んだ色の区間（signature の中のバイト位置
// ・字句器の無い言語は空＝単色）。documentation は `documentation` の平文（markdown
// は記号を落とした 形）、code はその中の行内コードと囲みのコードの範囲（等幅・薄い地）。addition
// は確定で一緒に足す 追加の編集の 1 行（ui_text の文に埋めた形・無ければ空）。公開
// aggregate（CPP-003）。
struct CompletionNoteText
{
    std::string signature;
    std::vector<PreviewCodeColor> signature_colors;
    std::string documentation;
    std::vector<OffsetRange> code;
    std::string addition;
};
} // namespace nenenib::core
