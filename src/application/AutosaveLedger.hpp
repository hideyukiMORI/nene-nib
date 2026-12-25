#pragma once

#include "AutosaveId.hpp"
#include "AutosaveMark.hpp"

#include <map>

namespace nenenib::application
{
// 退避の帳面（ADR 0137 の決定 2・追補 #1704）。タブの退避番号 → 退避したときの印（履歴の改訂番号と
// 保存の形）。持つのは application の controller で、AutosaveTick の道だけが読み書きする（1
// 打鍵の道では触らない）。
using AutosaveLedger = std::map<AutosaveId, AutosaveMark>;
} // namespace nenenib::application
