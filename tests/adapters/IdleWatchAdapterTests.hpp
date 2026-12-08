#pragma once

#include "SettingsVersionSixTests.hpp"

namespace nenenib::tests::adapters
{
// 起動画面の放置を見る OS の口（ADR 0203 の決定 1・2・#2205）。NibAdapterTests.cpp の長さの上限
// （CNF-014）のため分けた。数え方は呼び手の expect を借りる。この機械の OS の値を読むだけで、
// 値そのもの（電源・全画面・リモート）は機械によるので、読めることと番号の性質だけを確かめる。
void verify_idle_watch(Expect expect);
} // namespace nenenib::tests::adapters
