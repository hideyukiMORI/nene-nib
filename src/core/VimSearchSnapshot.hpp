#pragma once

#include "VimPattern.hpp"
#include "VimPatternCase.hpp"
#include "VimPatternFailure.hpp"
#include "VimSearchDirection.hpp"
#include "VimSmartcase.hpp"

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace nenenib::core
{
// 確定した検索の文字列・向き・解析成功/失敗を一緒に所有する（ADR 0102）。
// 本文の一致や検索の起点は持たず、既存parserの値だけを不変共有する。
// 大小の旗（#1041）は検索の時点の `ignorecase` `smartcase` で、`*` `#` は smartcase を見ない。
// 設定が変わったら recased で同じ文字列を新しい旗で解き直す（`n` は今の設定で探す・実測）。
class VimSearchSnapshot final
{
  public:
    VimSearchSnapshot(const VimSearchSnapshot &) = default;
    VimSearchSnapshot &operator=(const VimSearchSnapshot &) = default;

    [[nodiscard]] static VimSearchSnapshot from(std::string_view text, VimSearchDirection direction,
                                                VimPatternCase letter_case, VimSmartcase smartcase);
    // 行の足し（Vim の spats[0].off・`:/pat/+1` の `+1`・#2084）を覚えた値。
    // `n` `N` と空のパターンの検索が当たりの行に足し、行単位で動く。空は足し無し
    // （`+0` は 0 行の足しで、空と違う）。
    [[nodiscard]] VimSearchSnapshot with_line_offset(std::optional<std::int64_t> line_offset) const;
    // 置換のパターンとして覚えた値。searched は置換の前の「最後の検索」で、`:\/` はこちらを探す
    // （Vim の RE_SEARCH と RE_SUBST・#2084）。空は検索をまだしていない。
    [[nodiscard]] VimSearchSnapshot
    as_substitute(const std::optional<VimSearchSnapshot> &searched) const;
    // 検索として使った値（`n` は置換のパターンも検索のパターンにする）。
    [[nodiscard]] VimSearchSnapshot as_search() const;
    // 最後の検索のパターン（Vim の RE_SEARCH）。置換だけをして検索をしていなければ空。
    [[nodiscard]] std::optional<VimSearchSnapshot> searched() const;
    // 同じ文字列・向き・smartcase の扱いを、新しい旗で解き直した値。
    [[nodiscard]] VimSearchSnapshot recased(VimPatternCase letter_case) const;
    [[nodiscard]] std::string_view text() const & noexcept;
    std::string_view text() const && = delete;
    [[nodiscard]] VimSearchDirection direction() const noexcept;
    [[nodiscard]] VimSmartcase smartcase() const noexcept;
    [[nodiscard]] std::optional<std::int64_t> line_offset() const noexcept;
    [[nodiscard]] const std::expected<VimPattern, VimPatternFailure> &parsed() const & noexcept;
    const std::expected<VimPattern, VimPatternFailure> &parsed() const && = delete;

  private:
    struct Storage
    {
        std::string text;
        VimSearchDirection direction;
        VimSmartcase smartcase;
        std::expected<VimPattern, VimPatternFailure> parsed;
        std::optional<std::int64_t> line_offset = std::nullopt;
        // 置換のパターンか。真なら searched がその前の検索（無ければ空）。
        bool substitute = false;
        std::shared_ptr<const Storage> searched = nullptr;
    };

    explicit VimSearchSnapshot(std::shared_ptr<const Storage> storage);
    std::shared_ptr<const Storage> storage_;
};
} // namespace nenenib::core
