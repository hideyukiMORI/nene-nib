#include "VimSearchSnapshot.hpp"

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
    auto parsed = VimPattern::parse(owned, direction, applied_case(letter_case, smartcase));
    return VimSearchSnapshot(std::make_shared<const Storage>(
        Storage{std::move(owned), direction, smartcase, std::move(parsed)}));
}

VimSearchSnapshot VimSearchSnapshot::recased(VimPatternCase letter_case) const
{
    Storage next{*storage_};
    next.parsed =
        VimPattern::parse(next.text, next.direction, applied_case(letter_case, next.smartcase));
    if (next.searched != nullptr)
    {
        next.searched = VimSearchSnapshot(next.searched).recased(letter_case).storage_;
    }
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
}

VimSearchSnapshot VimSearchSnapshot::with_line_offset(std::optional<std::int64_t> line_offset) const
{
    if (line_offset == storage_->line_offset)
    {
        return *this;
    }
    Storage next{*storage_};
    next.line_offset = line_offset;
    return VimSearchSnapshot(std::make_shared<const Storage>(std::move(next)));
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
    return storage_->line_offset;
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
