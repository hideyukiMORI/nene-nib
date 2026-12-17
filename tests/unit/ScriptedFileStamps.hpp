#pragma once

#include "FileFailure.hpp"
#include "FileStamp.hpp"
#include "FileStampBatch.hpp"
#include "FileStampPort.hpp"
#include "FileStampRequest.hpp"
#include "FileStampTarget.hpp"

#include <cstddef>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// 開いているファイルの印を裏で読む口の替え玉（ADR 0202 の決定 2・段 2）。スレッドは持たず、ファイル
// も時計も読まない。check は頼んだ時点の仕込みの印で答えを作って預け（仕込みの無い経路は
// unreadable）、試験が finish で次の collect に載せる。呼ばれた回数を数える（決定 9 の静かな道）。
class ScriptedFileStamps final : public nenenib::application::FileStampPort
{
  public:
    void check(nenenib::application::FileStampRequest request) override
    {
        ++checks_;
        nenenib::application::FileStampBatch batch{request.ticket, {}};
        for (const nenenib::application::FileStampTarget &target : request.targets)
        {
            const auto found = stamps_.find(target.second.text());
            batch.stamps.emplace_back(
                target.first,
                found == stamps_.end()
                    ? std::expected<nenenib::application::FileStamp,
                                    nenenib::application::FileFailure>(
                          std::unexpected(nenenib::application::FileFailure::unreadable))
                    : found->second);
        }
        requests_.push_back(std::move(request));
        held_.push_back(std::move(batch));
    }

    [[nodiscard]] std::vector<nenenib::application::FileStampBatch> collect() override
    {
        ++collects_;
        return std::exchange(outcomes_, {});
    }

    // この経路の印（時計は読まず、試験が決めた値）。
    void
    hold(std::string path,
         std::expected<nenenib::application::FileStamp, nenenib::application::FileFailure> stamp)
    {
        stamps_.insert_or_assign(std::move(path), stamp);
    }
    // 預けた答えを全部、次の collect に載せる。製品の棚（FileStampShelf）と同じく、たまりが空から
    // 1 つ以上になったときだけ合図を数える（引かれずに残った答えがあると次の合図は出ない）。
    void finish()
    {
        if (outcomes_.empty() && !held_.empty())
        {
            ++signals_;
        }
        for (auto &batch : held_)
        {
            outcomes_.push_back(std::move(batch));
        }
        held_.clear();
    }
    [[nodiscard]] std::size_t checks() const noexcept
    {
        return checks_;
    }
    [[nodiscard]] std::size_t collects() const noexcept
    {
        return collects_;
    }
    [[nodiscard]] std::size_t signals() const noexcept
    {
        return signals_;
    }
    [[nodiscard]] const std::vector<nenenib::application::FileStampRequest> &
    requests() const noexcept
    {
        return requests_;
    }

  private:
    std::map<std::string,
             std::expected<nenenib::application::FileStamp, nenenib::application::FileFailure>,
             std::less<>>
        stamps_;
    std::vector<nenenib::application::FileStampRequest> requests_;
    std::vector<nenenib::application::FileStampBatch> held_;
    std::vector<nenenib::application::FileStampBatch> outcomes_;
    std::size_t checks_ = 0;
    std::size_t collects_ = 0;
    std::size_t signals_ = 0;
};
} // namespace nenenib::tests
