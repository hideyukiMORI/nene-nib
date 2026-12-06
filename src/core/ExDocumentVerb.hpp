#pragma once

#include <cstdint>

namespace nenenib::core
{
// 保存・終了の条件。実行は controller が既存の文書操作へ写す（ADR 0066）。update は変わっている
// ときだけ write（`:up[date]`）、quit_all と quit_all_force は全部のタブを閉じて窓を閉じる
// （`:qa[ll]` `:quita[ll]` と `!`・#2190）。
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
    quit_all_force
};
} // namespace nenenib::core
