#pragma once

#include <cstdint>

namespace nenenib::core
{
// エクスプローラーで作る・名前を変えるときに断る名前の理由（ADR 0204 の決定 4）。閉じた集合で、
// application が 1 行の知らせへ写す（増えたら写し先の switch が落ちる・CPP-002）。
// empty は空、invalid_text は UTF-8 として読めない、dot_name は `.` と `..`、forbidden_character は
// `\ / : * ? " < > |` と制御文字 （U+0000〜U+001F）、trailing_dot_or_space は末尾の `.`
// か空白、reserved は装置の予約名 （device_name）、too_long は UTF-16 で 255 単位を超える。
enum class EntryNameProblem : std::uint8_t
{
    empty,
    invalid_text,
    dot_name,
    forbidden_character,
    trailing_dot_or_space,
    reserved,
    too_long
};
} // namespace nenenib::core
