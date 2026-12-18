#pragma once

#include <cstdint>

namespace nenenib::core
{
// 保存・終了の条件。実行は controller が既存の文書操作へ写す（ADR 0066）。update は変わっている
// ときだけ write（`:up[date]`）、quit_all と quit_all_force は全部のタブを閉じて窓を閉じる
// （`:qa[ll]` `:quita[ll]` と `!`・#2190）。reload は
// `:e!`（引数なし）の読み直しで、変更を捨てるかを 聞く ui の操作「読み直す」へ渡す（ADR 0202 の決定
// 5）。
enum class ExDocumentVerb : std::uint8_t
{
    write,
    quit,
    quit_force,
    write_quit,
    update_quit,
    save_as,
    update,
    quit_all,
    quit_all_force,
    reload,
    // `:checkt[ime]`（#2327・ADR 0202 の決定 8）。開いているタブのファイルが外で変わっていないかを
    // 裏で確かめる（窓が前面に戻ったときと同じ確かめ）。
    check_outside,
    // `:wa[ll]` と `:wqa[ll]` `:xa[ll]`（#2202・ADR 0056 の 2026-12-08 の追補）。名前のある未保存の
    // タブを切り替えずに全部書き、write_quit_tabs は残りが無ければ窓を閉じる。`!` は同じ条件（Nib
    // には readonly の設定が無く、外の変更の確かめも飛ばさない・施主決定 D160）。
    write_tabs,
    write_quit_tabs
};
} // namespace nenenib::core
