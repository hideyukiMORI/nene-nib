#pragma once

#include <cstdint>

namespace nenenib::application
{
// すべてのタブを書く道（#2202・ADR 0056 の 2026-12-08 の追補）で、タブを書かずに残した理由。文は
// 来た道で変わる（`:wa` は Vim の報せの形・F1 とタブのメニューは ui_text の文・D82）。
enum class TabMissReason : std::uint8_t
{
    // 名前が無い（Vim の E141）。
    untitled,
    // 書けなかった（拒否・場所が無いなど）。
    unwritten,
    // 今の文字コードで書けない字がある。
    unencodable,
    // 外で変わった（印か中身が保存時点と違う・書き手が開いたまま）。
    outside_changed,
    // 外で消えたか名前が変わった。
    outside_missing,
    // 問いの答えの読み直しが大きすぎて済んでいない。
    reload_too_large,
    // 問いの答えの読み直しで読めなかった。
    reload_unread,
    // `.nibrc` に誤りがある（D143・#2472）。
    nibrc_errors
};
} // namespace nenenib::application
