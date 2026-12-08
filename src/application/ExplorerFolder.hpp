#pragma once

#include "ExplorerEntry.hpp"
#include "FilePath.hpp"

#include <cstdint>
#include <vector>

namespace nenenib::application
{
// エクスプローラーが頼んで読み終えていないフォルダの控え（ADR 0162 の決定 5）。ticket は要求の券
// （Ctrl+P の面と共用の通し番号）、folder は頼んだフォルダの経路（届いたときに木の節を経路で引き
// 直す）、entries は今の券で届いた分。最後の batch で木へ置いて控えを消す。refresh は頼んだときに
// 節が読み込み済みだったか（読み直し）、by_hand は使う人が頼んだ読み直しか（失敗の扱いを決める・
// #2226 の裁定 m1）。公開 aggregate（CPP-003）。
struct ExplorerFolder
{
    std::uint64_t ticket;
    core::FilePath folder;
    std::vector<core::ExplorerEntry> entries;
    bool refresh;
    bool by_hand;
};
} // namespace nenenib::application
