#pragma once

#include "AutosaveId.hpp"

#include <cstddef>

namespace nenenib::ui::win32
{
// アクティブなタブの退避番号と帯の位置と帯のタブの本数（ADR 0056 の 2026-12-22 の追補・#2439 の
// レビュー）。窓が controller の tab_ids と active_tab から作り、掴んだタブを番号で確かめる。
// どの欄も単独で妥当な値なので公開 aggregate（CPP-003）。
struct TabHeld
{
    application::AutosaveId id;
    std::size_t at;
    std::size_t count;
};
} // namespace nenenib::ui::win32
