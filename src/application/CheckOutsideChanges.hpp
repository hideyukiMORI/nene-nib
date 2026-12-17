#pragma once

namespace nenenib::application
{
// 開いているタブのファイルが外で変わっていないかを裏で確かめる（ADR 0202 の決定 8・`:checktime` と
// F1 の操作「外の変更を確かめる」）。確かめ方は窓が前面に戻った合図 WindowActivated と同じだが、
// これは使う人の操作の側（is_signal に載せない）。中身の無い公開 aggregate（CPP-003）。
struct CheckOutsideChanges
{
};
} // namespace nenenib::application
