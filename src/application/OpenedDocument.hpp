#pragma once

#include "FileStamp.hpp"
#include "TextBuffer.hpp"
#include "TextEncoding.hpp"

#include <optional>

namespace nenenib::application
{
// 読み・符号化の判定・検証・改行の索引まで揃った文書（ADR 0159 の決定 2）。application は
// text を move で採用するだけ。stamp は中身を読む前に同じファイルから読んだ印（ADR 0202 の決定 1・
// 読めなかった・印を持たない読み手は値なし）。公開 aggregate（CPP-003）。
struct OpenedDocument
{
    core::TextBuffer text;
    core::TextEncoding encoding;
    std::optional<FileStamp> stamp = std::nullopt;
    // 外の変更の比べの読みで、読む前にほかの書き手がファイルを書き込みで開いていた（ADR 0202 の
    // 追補 4）。開く道の読みでは見ない（いつも偽）。
    bool writer_open = false;
};
} // namespace nenenib::application
