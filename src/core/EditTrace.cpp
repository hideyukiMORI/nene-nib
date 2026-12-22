#include "EditTrace.hpp"

namespace nenenib::core
{
namespace
{
constexpr std::uint8_t low_bits = 0x7FU;
constexpr std::uint8_t more_bit = 0x80U;
constexpr unsigned bits_per_byte = 7U;
} // namespace

EditTrace::EditTrace(Offset at, std::span<const VimBlockEdit> pieces, PiecesTop top) : top_(top)
{
    std::size_t end = at.value;
    for (const VimBlockEdit &piece : pieces)
    {
        push_number(piece.range.begin.value - end);
        push_number(piece.range.end.value - piece.range.begin.value);
        push_number(piece.utf8.size());
        end = piece.range.end.value;
    }
    bytes_.shrink_to_fit();
}

PiecesTop EditTrace::top() const noexcept
{
    return top_;
}

void EditTrace::push_number(std::size_t value)
{
    while (value > low_bits)
    {
        bytes_.push_back(static_cast<std::uint8_t>((value & low_bits) | more_bit));
        value >>= bits_per_byte;
    }
    bytes_.push_back(static_cast<std::uint8_t>(value));
}

std::size_t EditTrace::number_at(std::size_t &read) const noexcept
{
    std::size_t value = 0;
    unsigned shift = 0;
    while (read < bytes_.size())
    {
        const std::uint8_t byte = bytes_[read];
        ++read;
        value |= static_cast<std::size_t>(byte & low_bits) << shift;
        if ((byte & more_bit) == 0)
        {
            break;
        }
        shift += bits_per_byte;
    }
    return value;
}
} // namespace nenenib::core
