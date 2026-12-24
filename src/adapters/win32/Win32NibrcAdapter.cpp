#include "Win32NibrcAdapter.hpp"

#include "AbsolutePath.hpp"
#include "FileFailure.hpp"
#include "NibrcLimits.hpp"
#include "Utf16.hpp"

#include <windows.h>

#include <string>
#include <utility>

namespace nenenib::adapters::win32
{
namespace
{
using application::FileFailure;
using application::NibrcFailure;

// `%USERPROFILE%` の値（UTF-8）。無い・長すぎる・UTF-16 として壊れていれば空。
[[nodiscard]] std::string user_profile()
{
    constexpr wchar_t variable[] = L"USERPROFILE";
    const DWORD length = GetEnvironmentVariableW(variable, nullptr, 0);
    if (length == 0 || length > 32768)
    {
        return {};
    }
    std::wstring directory(length, L'\0');
    const DWORD copied = GetEnvironmentVariableW(variable, directory.data(), length);
    if (copied == 0 || copied >= length)
    {
        return {};
    }
    directory.resize(copied);
    auto utf8 = core::to_utf8(directory);
    if (!utf8)
    {
        return {};
    }
    return std::move(utf8).value();
}

[[nodiscard]] NibrcFailure nibrc_failure_of(FileFailure failure) noexcept
{
    return failure == FileFailure::too_large ? NibrcFailure::too_large : NibrcFailure::unreadable;
}
} // namespace

std::vector<core::FilePath> home_nibrc_places()
{
    std::string home = user_profile();
    if (!rooted_path_text(home))
    {
        return {};
    }
    while (home.ends_with('\\') || home.ends_with('/'))
    {
        home.pop_back();
    }
    const auto direct = core::FilePath::parse(home + "\\.nibrc");
    const auto nested = core::FilePath::parse(home + "\\.config\\nib\\nibrc");
    if (!direct || !nested)
    {
        return {};
    }
    return {direct.value(), nested.value()};
}

Win32NibrcAdapter::Win32NibrcAdapter(application::FilePort &files,
                                     std::vector<core::FilePath> places)
    : files_(files), places_(std::move(places))
{
}

std::optional<Win32NibrcAdapter::Present> Win32NibrcAdapter::first_present()
{
    for (std::size_t index = 0; index < places_.size(); ++index)
    {
        auto bytes = files_.read(places_.at(index), core::nibrc_byte_limit);
        if (bytes || bytes.error() != FileFailure::not_found)
        {
            return Present{index, std::move(bytes)};
        }
    }
    return std::nullopt;
}

std::expected<std::optional<application::NibrcSource>, NibrcFailure> Win32NibrcAdapter::read()
{
    const auto present = first_present();
    if (!present.has_value())
    {
        return std::optional<application::NibrcSource>{};
    }
    const auto &[index, bytes] = present.value();
    if (!bytes)
    {
        return std::unexpected(nibrc_failure_of(bytes.error()));
    }
    return application::NibrcSource{places_.at(index), std::string(bytes.value().view())};
}

std::span<const core::FilePath> Win32NibrcAdapter::places() const noexcept
{
    return places_;
}

std::optional<core::FilePath> Win32NibrcAdapter::found()
{
    const auto present = first_present();
    if (!present.has_value())
    {
        return std::nullopt;
    }
    return places_.at(present.value().first);
}
} // namespace nenenib::adapters::win32
