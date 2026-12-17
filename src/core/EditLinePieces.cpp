#include "EditLinePieces.hpp"

#include "Offset.hpp"
#include "OffsetRange.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace nenenib::core
{
namespace
{
// UTF-8 の続きのバイト（10xxxxxx）。
[[nodiscard]] constexpr bool continuation_byte(char byte) noexcept
{
    return (static_cast<unsigned char>(byte) & 0xC0U) == 0x80U;
}

// 2 つの行の頭の同じバイトの長さ。コードポイントの途中で切らない。
[[nodiscard]] std::size_t same_head(std::string_view removed, std::string_view inserted) noexcept
{
    const auto [left, right] = std::ranges::mismatch(removed, inserted);
    auto head = static_cast<std::size_t>(left - removed.begin());
    while (head > 0 && ((head < removed.size() && continuation_byte(removed[head])) ||
                        (head < inserted.size() && continuation_byte(inserted[head]))))
    {
        --head;
    }
    return head;
}

// 頭を除いた残りの尾の同じバイトの長さ。尾の始まりをコードポイントの途中にしない。
[[nodiscard]] std::size_t same_tail(std::string_view removed, std::string_view inserted) noexcept
{
    std::size_t tail = 0;
    while (tail < removed.size() && tail < inserted.size() &&
           removed[removed.size() - 1 - tail] == inserted[inserted.size() - 1 - tail])
    {
        ++tail;
    }
    while (tail > 0 &&
           ((tail < removed.size() && continuation_byte(removed[removed.size() - tail])) ||
            (tail < inserted.size() && continuation_byte(inserted[inserted.size() - tail]))))
    {
        --tail;
    }
    return tail;
}

// 次の行の長さ（改行を含まない）。改行が無ければ残りの全部。
[[nodiscard]] std::size_t line_length(std::string_view text, std::size_t from) noexcept
{
    const std::size_t found = text.find('\n', from);
    return (found == std::string_view::npos ? text.size() : found) - from;
}

// 1 行ぶんの違いを列に足す。at は編集の前の本文の上のその行の始まり。
void push_line_piece(std::vector<VimBlockEdit> &pieces, Offset at, std::string_view removed,
                     std::string_view inserted)
{
    if (removed == inserted)
    {
        return;
    }
    const std::size_t head = same_head(removed, inserted);
    const std::size_t tail = same_tail(removed.substr(head), inserted.substr(head));
    const Offset begin{at.value + head};
    pieces.push_back(
        VimBlockEdit{OffsetRange{begin, Offset{at.value + removed.size() - tail}},
                     std::string(inserted.substr(head, inserted.size() - head - tail))});
}
} // namespace

std::vector<VimBlockEdit> edit_line_pieces(const Edit &edit)
{
    const std::string_view removed = edit.removed;
    const std::string_view inserted = edit.inserted;
    const auto lines = std::ranges::count(removed, '\n');
    if (lines == 0 || lines != std::ranges::count(inserted, '\n'))
    {
        return {};
    }
    std::vector<VimBlockEdit> pieces;
    std::size_t read = 0;
    std::size_t written = 0;
    // 改行の数が同じなので、消した本文の行と入れた本文の行は同じ回数で尽きる。
    while (read <= removed.size())
    {
        const std::size_t old_length = line_length(removed, read);
        const std::size_t new_length = line_length(inserted, written);
        push_line_piece(pieces, Offset{edit.at.value + read}, removed.substr(read, old_length),
                        inserted.substr(written, new_length));
        read += old_length + 1;
        written += new_length + 1;
    }
    return pieces;
}
} // namespace nenenib::core
