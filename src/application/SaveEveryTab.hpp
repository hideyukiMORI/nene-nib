#pragma once

namespace nenenib::application
{
// 名前のある未保存のタブを切り替えずに全部書く（#2202・ADR 0056 の 2026-12-08 の追補の決定 2）。
// Ex の `:wa` `:wqa` `:xa` と、F1 の一覧・タブのメニューの操作「すべて保存」が同じ 1 本を通す。
// quit は全部書けたら窓を閉じる（`:wqa` `:xa`）。vim_messages は知らせを Vim の報せの形（`:w` と
// 同じ Written）にする（Ex から）。active_answered は見ているタブが外の変更の問いで片付いた後の
// 続き（ui が答えの意図の後に送る・見ているタブは書かずに残りを書く）。どの欄も単独で妥当な値
// なので公開 aggregate（CPP-003）。
struct SaveEveryTab
{
    bool quit = false;
    bool vim_messages = false;
    bool active_answered = false;
};
} // namespace nenenib::application
