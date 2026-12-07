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
};
} // namespace nenenib::application
