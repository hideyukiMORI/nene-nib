#pragma once

#include "CodePagePort.hpp"
#include "DocumentDecoding.hpp"
#include "DocumentReadFinished.hpp"
#include "DocumentReadOutcome.hpp"
#include "DocumentReadPort.hpp"
#include "DocumentReadRequest.hpp"
#include "DocumentReadThread.hpp"
#include "FileFailure.hpp"
#include "FileIdentity.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileStamp.hpp"
#include "OpenedDocument.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace nenenib::tests
{
// 開く道の読みの替え玉（ADR 0159 の決定 10）。スレッドは持たない。読むのは借りた FilePort と
// CodePagePort（ScriptedFiles と ScriptedCodePages）で、製品の同期の道と同じ判定と復号を通す。
// 本文が defer_above を超える要求は揃えた結果を券ごとに預けて値なしを返し、試験が finish で
// 次の collect に載せる（serve で進み具合や任意の結果も積める）。既定は全部を同期に揃える。
class ScriptedDocumentReads final : public nenenib::application::DocumentReadPort
{
  public:
    ScriptedDocumentReads(nenenib::application::FilePort &files,
                          nenenib::application::CodePagePort &code_pages)
        : files_(files), code_pages_(code_pages)
    {
    }

    [[nodiscard]] std::optional<nenenib::application::DocumentReadOutcome>
    request(nenenib::application::DocumentReadRequest request) override
    {
        requests_.push_back(request);
        auto document = nenenib::application::read_opened_document(
            files_, code_pages_, request.path, request.maximum_bytes);
        const auto stamp = stamps_.find(request.path.text());
        if (document.has_value() && stamp != stamps_.end())
        {
            document.value().stamp = stamp->second;
        }
        const auto identity = identities_.find(request.path.text());
        if (document.has_value() && identity != identities_.end())
        {
            document.value().identity = nenenib::application::FileIdentity{
                nenenib::core::FilePath::parse(identity->second).value()};
        }
        if (document.has_value() && writers_.contains(request.path.text()))
        {
            document.value().writer_open = true;
        }
        // 外の変更の比べの読み（worker）は小さなファイルも裏へ回す（製品の adapter と同じ）。
        if (request.thread == nenenib::application::DocumentReadThread::worker ||
            (document.has_value() && document.value().text.size_bytes() > defer_above_))
        {
            held_.insert_or_assign(request.ticket, std::move(document));
            return std::nullopt;
        }
        return nenenib::application::DocumentReadFinished{request.ticket, std::move(document)};
    }

    void cancel(std::uint64_t ticket) override
    {
        cancels_.push_back(ticket);
    }

    [[nodiscard]] std::vector<nenenib::application::DocumentReadOutcome> collect() override
    {
        ++collects_;
        return std::exchange(outcomes_, {});
    }

    // この経路の読みに添える印（ADR 0202 の決定 1）。時計は読まず、印は試験が決めた値。決めて
    // いない経路の読みは印なし（保存の前の確かめをしない）。
    void stamp_at(std::string path, nenenib::application::FileStamp stamp)
    {
        stamps_.insert_or_assign(std::move(path), stamp);
    }
    // この経路の読みに添える実体の名前（ADR 0056 の 2026-12-18 の追補・#2352）。決めていない経路の
    // 読みは名前なし（経路の文字列の比べだけ）。
    void identity_at(std::string path, std::string identity)
    {
        identities_.insert_or_assign(std::move(path), std::move(identity));
    }
    // この経路をほかの書き手が書き込みで開いたまま（ADR 0202 の追補 4）か。以後の読みに添える。
    void writer_at(std::string path, bool open)
    {
        if (open)
        {
            writers_.insert(std::move(path));
            return;
        }
        writers_.erase(path);
    }
    // 本文がこの大きさ（バイト）を超える要求を裏へ回す。
    void defer_above(std::size_t bytes) noexcept
    {
        defer_above_ = bytes;
    }
    // 次の collect が返す値を足す（数えない）。
    void serve(nenenib::application::DocumentReadOutcome outcome)
    {
        outcomes_.push_back(std::move(outcome));
    }
    // 預けた券を全部、頼んだ順に次の collect に載せる。
    void finish_all()
    {
        for (const auto &request : requests_)
        {
            if (held_.contains(request.ticket))
            {
                finish(request.ticket);
            }
        }
    }
    // 預けた券を、読みの失敗 failure として次の collect に載せる。
    void fail(std::uint64_t ticket, nenenib::application::FileFailure failure)
    {
        held_.insert_or_assign(ticket, std::unexpected(failure));
        finish(ticket);
    }
    // 預けた券の結果を次の collect に載せる。
    void finish(std::uint64_t ticket)
    {
        auto found = held_.find(ticket);
        outcomes_.emplace_back(
            nenenib::application::DocumentReadFinished{ticket, std::move(found->second)});
        held_.erase(found);
    }
    [[nodiscard]] const std::vector<nenenib::application::DocumentReadRequest> &
    requests() const noexcept
    {
        return requests_;
    }
    [[nodiscard]] const std::vector<std::uint64_t> &cancels() const noexcept
    {
        return cancels_;
    }
    [[nodiscard]] std::size_t collects() const noexcept
    {
        return collects_;
    }

  private:
    nenenib::application::FilePort &files_;
    nenenib::application::CodePagePort &code_pages_;
    std::size_t defer_above_ = std::numeric_limits<std::size_t>::max();
    std::vector<nenenib::application::DocumentReadRequest> requests_;
    std::vector<std::uint64_t> cancels_;
    std::vector<nenenib::application::DocumentReadOutcome> outcomes_;
    std::map<std::uint64_t,
             std::expected<nenenib::application::OpenedDocument, nenenib::application::FileFailure>>
        held_;
    std::size_t collects_ = 0;
    std::map<std::string, nenenib::application::FileStamp, std::less<>> stamps_;
    std::map<std::string, std::string, std::less<>> identities_;
    std::set<std::string, std::less<>> writers_;
};
} // namespace nenenib::tests
