#include "VimSearchSnapshot.hpp"

#include "VimSearchCommand.hpp"

#include <utility>

namespace nenenib::core
{
VimSearchSnapshot::VimSearchSnapshot(std::shared_ptr<const Storage> storage)
    : storage_(std::move(storage))
{
}

namespace
{
// `*` `#` は smartcase を見ず ignorecase だけを見る（Vim の no_scs・実測）。
[[nodiscard]] VimPatternCase applied_case(VimPatternCase letter_case,
                                          VimSmartcase smartcase) noexcept
{
    switch (smartcase)
    {
    case VimSmartcase::honored:
        return letter_case;
    case VimSmartcase::ignored:
        return letter_case == VimPatternCase::smart ? VimPatternCase::ignore : letter_case;
    }
    std::unreachable();
}
} // namespace

VimSearchSnapshot VimSearchSnapshot::from(std::string_view text, VimSearchDirection direction,
                                          VimPatternCase letter_case, VimSmartcase smartcase)
{
    std::string owned{text};
    auto parsed = vim_search_pattern(owned, direction, applied_case(letter_case, smartcase));
    return VimSearchSnapshot(std::make_shared<const Storage>(
        Storage{std::move(owned), direction, smartcase, std::move(parsed)}));
}

VimSearchSnapshot VimSearchSnapshot::recased(VimPatternCase letter_case) const
{
    Storage next{*storage_};
    next.parsed =
        vim_search_pattern(next.text, next.direction, applied_case(letter_case, next.smartcase));
    if (next.searched != nullptr)
    {
        next.searched = VimSearchSnapshot(next.searched).recased(letter_case).storage_;
    }
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
}

VimSearchSnapshot VimSearchSnapshot::with_offset(std::optional<VimSearchOffset> offset) const
{
    if (offset == storage_->offset)
    {
        return *this;
    }
    Storage next{*storage_};
    next.offset = offset;
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
}

VimSearchSnapshot VimSearchSnapshot::with_line_offset(std::optional<std::int64_t> line_offset) const
{
    return with_offset(
        line_offset.has_value()
            ? std::optional{VimSearchOffset{VimSearchOffsetKind::line, line_offset.value()}}
            : std::nullopt);
}

VimSearchSnapshot
VimSearchSnapshot::as_substitute(const std::optional<VimSearchSnapshot> &searched) const
{
    Storage next{*storage_};
    next.substitute = true;
    next.searched = searched.has_value() ? searched.value().storage_ : nullptr;
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
}

VimSearchSnapshot VimSearchSnapshot::as_search() const
{
    if (!storage_->substitute)
    {
        return *this;
    }
    Storage next{*storage_};
    next.substitute = false;
    next.searched = nullptr;
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
}

std::optional<VimSearchSnapshot> VimSearchSnapshot::searched() const
{
    if (!storage_->substitute)
    {
        return *this;
    }
    return storage_->searched != nullptr ? std::optional{VimSearchSnapshot(storage_->searched)}
                                         : std::nullopt;
}

std::optional<std::int64_t> VimSearchSnapshot::line_offset() const noexcept
{
    const auto &offset = storage_->offset;
    return offset.has_value() && offset.value().kind == VimSearchOffsetKind::line
               ? std::optional{offset.value().amount}
               : std::nullopt;
}

const std::optional<VimSearchOffset> &VimSearchSnapshot::offset() const & noexcept
{
    return storage_->offset;
}

VimSmartcase VimSearchSnapshot::smartcase() const noexcept
{
    return storage_->smartcase;
}

std::string_view VimSearchSnapshot::text() const & noexcept
{
    return storage_->text;
}

VimSearchDirection VimSearchSnapshot::direction() const noexcept
{
    return storage_->direction;
}

const std::expected<VimPattern, VimPatternFailure> &VimSearchSnapshot::parsed() const & noexcept
{
    return storage_->parsed;
}
} // namespace nenenib::core
