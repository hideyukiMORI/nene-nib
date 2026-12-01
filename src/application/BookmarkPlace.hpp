#pragma once

#include <cstdint>

namespace nenenib::application
{
// 付け外しの対象がどちらの登録か（ADR 0198 の決定 3）。file は bookmarks.v1、folder は
// folders.v1。
enum class BookmarkPlace : std::uint8_t
{
    file,
    folder
};
} // namespace nenenib::application
