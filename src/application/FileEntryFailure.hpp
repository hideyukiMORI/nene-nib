#pragma once

#include <cstdint>

namespace nenenib::application
{
// エクスプローラーでファイルとフォルダを作る・名前を変える・ごみ箱へ送るときの失敗（ADR 0204 の
// 決定 5・ARC-010）。期待される失敗の閉じた集合で、application が 1 行の知らせへ写す。開く・保存の
// FileFailure とは混ぜない。
// already_exists は同じ名前が在る、access_denied は拒否、not_found は対象か置き場が無い、
// invalid_name は OS が名前を断った（core の検査をすり抜けた物）、in_use はほかのプログラムが
// 開いている、not_recyclable はごみ箱へ送れない場所なので消さなかった、recycled_permanently は
// ごみ箱へ入らずに消えた（起きないはずの値・黙らずに知らせる）、cancelled は OS が途中で止めた、
// failed はそのほか。
enum class FileEntryFailure : std::uint8_t
{
    already_exists,
    access_denied,
    not_found,
    invalid_name,
    in_use,
    not_recyclable,
    recycled_permanently,
    cancelled,
    failed
};
} // namespace nenenib::application
