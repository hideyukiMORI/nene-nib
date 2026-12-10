#pragma once

#include "FileEntryFailure.hpp"
#include "FileEntryPort.hpp"
#include "FilePath.hpp"
#include "TrashOutcome.hpp"
#include "TrashRequest.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// エクスプローラーからファイルとフォルダを作る・名前を変える・ごみ箱へ送る口の替え玉（ADR 0204 の
// 段 B1）。OS もスレッドも持たない。作る・名前の変更は「フォルダ ＋ `\` ＋ 名前」の経路を返し、
// refuse で仕込んだ失敗があれば次の 1 回だけそれを返す。trash は頼みを覚えるだけで、collect が返す
// 結果は serve で先に仕込む（仕込んだ分は次の collect が全部を返し、その後は空）。呼ばれた回数を
// 数える（verify_quiet_paths が読む）。
class ScriptedFileEntries final : public nenenib::application::FileEntryPort
{
  public:
    using Made = std::expected<nenenib::core::FilePath, nenenib::application::FileEntryFailure>;

    [[nodiscard]] Made create_file(const nenenib::core::FilePath &folder,
                                   std::string_view name) override
    {
        created_files_.push_back(joined(folder.text(), name));
        return answer(created_files_.back());
    }

    [[nodiscard]] Made create_folder(const nenenib::core::FilePath &folder,
                                     std::string_view name) override
    {
        created_folders_.push_back(joined(folder.text(), name));
        return answer(created_folders_.back());
    }

    [[nodiscard]] Made rename(const nenenib::core::FilePath &path, std::string_view name) override
    {
        const std::string_view text = path.text();
        const std::size_t cut = text.find_last_of("\\/");
        const std::string folder(cut == std::string_view::npos ? std::string_view{}
                                                               : text.substr(0, cut));
        renamed_.emplace_back(std::string(text), joined(folder, name));
        return answer(renamed_.back().second);
    }

    void trash(nenenib::application::TrashRequest request) override
    {
        trashed_.push_back(std::move(request));
    }

    [[nodiscard]] std::vector<nenenib::application::TrashOutcome> collect() override
    {
        ++collects_;
        return std::exchange(outcomes_, {});
    }

    // 次の作る・名前の変更の 1 回が返す失敗。
    void refuse(nenenib::application::FileEntryFailure failure)
    {
        refusal_ = failure;
    }
    // 次の collect が返す結果を足す（数えない）。
    void serve(nenenib::application::TrashOutcome outcome)
    {
        outcomes_.push_back(std::move(outcome));
    }
    [[nodiscard]] const std::vector<std::string> &created_files() const noexcept
    {
        return created_files_;
    }
    [[nodiscard]] const std::vector<std::string> &created_folders() const noexcept
    {
        return created_folders_;
    }
    // 名前を変えた前と後の経路。
    [[nodiscard]] const std::vector<std::pair<std::string, std::string>> &renamed() const noexcept
    {
        return renamed_;
    }
    [[nodiscard]] const std::vector<nenenib::application::TrashRequest> &trashed() const noexcept
    {
        return trashed_;
    }
    [[nodiscard]] std::size_t collects() const noexcept
    {
        return collects_;
    }
    // port を呼んだ回数（作る・名前の変更・ごみ箱の頼み・collect の和）。
    [[nodiscard]] std::size_t touches() const noexcept
    {
        return created_files_.size() + created_folders_.size() + renamed_.size() + trashed_.size() +
               collects_;
    }

  private:
    [[nodiscard]] static std::string joined(std::string_view folder, std::string_view name)
    {
        std::string text(folder);
        if (!text.empty() && !text.ends_with('\\') && !text.ends_with('/'))
        {
            text += '\\';
        }
        text += name;
        return text;
    }

    [[nodiscard]] Made answer(const std::string &path)
    {
        if (refusal_.has_value())
        {
            const auto failure = refusal_.value();
            refusal_.reset();
            return std::unexpected(failure);
        }
        auto parsed = nenenib::core::FilePath::parse(path);
        if (!parsed)
        {
            return std::unexpected(nenenib::application::FileEntryFailure::invalid_name);
        }
        return std::move(parsed).value();
    }

    std::vector<std::string> created_files_;
    std::vector<std::string> created_folders_;
    std::vector<std::pair<std::string, std::string>> renamed_;
    std::vector<nenenib::application::TrashRequest> trashed_;
    std::vector<nenenib::application::TrashOutcome> outcomes_;
    std::optional<nenenib::application::FileEntryFailure> refusal_;
    std::size_t collects_ = 0;
};
} // namespace nenenib::tests
