#pragma once

#include "CodePagePort.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadRequest.hpp"

#include <functional>

namespace nenenib::adapters::win32
{
// 外の変更の比べの読み（ADR 0202 の決定 4 と追補 4）。開くところから全部を worker のスレッドで行う
// （届かないネットワークの経路でも UI のスレッドは待たない）。ほかの道具の邪魔をしないよう
// FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE で開き、読む前と読んだ後の印を同じハンドル
// から読んで、違えば changed_while_reading で答える（呼び手は答えを捨てて確かめ直しを待つ）。
// 読みと復号は開く道と同じ read_all と opened_document_of の 1 本。印は読む前の値を添える。
[[nodiscard]] application::DocumentReadFinished
outside_document_read(const application::DocumentReadRequest &request,
                      application::CodePagePort &code_pages);
// 同じ読みで、中身を読み終えた後・後の印を読む前に between を呼ぶ口（adapter の試験が外の書き込みと
// 置き換えを挟む）。製品は上の 1 本を通る。
[[nodiscard]] application::DocumentReadFinished
outside_document_read(const application::DocumentReadRequest &request,
                      application::CodePagePort &code_pages, const std::function<void()> &between);
} // namespace nenenib::adapters::win32
