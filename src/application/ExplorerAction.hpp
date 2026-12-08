#pragma once

#include <cstdint>

namespace nenenib::application
{
// エクスプローラーのファイル操作の 1 つ（#1014・ADR 0204 の決定 4）。面の鍵（Enter・a・A・r と F2・
// d と Delete）と F1 の一覧（と木のメニュー）が同じ値を送り、controller の begin_explorer_action の
// 1 本が受ける。値が増えたら写し先の switch がコンパイルで落ちる（CPP-002）。
enum class ExplorerAction : std::uint8_t
{
    // 選んだ行を開く（Enter と同じ・ファイルは開いて本文へ焦点・フォルダは開く）。
    open,
    // 「新しいファイル: 」を開く。
    new_file,
    // 「新しいフォルダ: 」を開く。
    new_folder,
    // 選んだ行の「新しい名前: 」を開く。
    rename,
    // 選んだ行をごみ箱へ送るかを y / n で聞く。
    trash
};
} // namespace nenenib::application
