#include "DiskVerdictRule.hpp"

#include "DocumentByteLimit.hpp"

#include <cstdint>
#include <expected>

namespace nenenib::application
{
DiskVerdict disk_verdict(const std::expected<FileStamp, FileFailure> &seen, FileStamp remembered,
                         DiskState disk) noexcept
{
    if (!seen.has_value())
    {
        // 無いときだけ missing。拒否・共有違反・ネットワークは「分からない」で何も変えない。
        return seen.error() == FileFailure::not_found ? DiskVerdict::missing
                                                      : DiskVerdict::unchanged;
    }
    if (disk == DiskState::missing)
    {
        return DiskVerdict::returned;
    }
    if (seen.value() == remembered)
    {
        return DiskVerdict::unchanged;
    }
    return seen.value().size > std::uint64_t{core::outside_compare_bytes} ? DiskVerdict::diverged
                                                                          : DiskVerdict::compare;
}
} // namespace nenenib::application
