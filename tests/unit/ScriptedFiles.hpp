#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileStamp.hpp"
#include "SealedBytes.hpp"
#include "WrittenFile.hpp"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nenenib::tests
{
using nenenib::application::FileFailure;
using nenenib::application::FileIdentity;
using nenenib::application::FilePort;
using nenenib::application::FileStamp;
using nenenib::application::FileWriteMode;
using nenenib::application::WriteNaming;
using nenenib::application::WrittenFile;
using nenenib::core::FilePath;
using nenenib::core::SealedBytes;
using Bytes = std::expected<std::string, FileFailure>;

// 偽のファイル。OS に触れずに「読めた」「読めない」「書けない」を作り分ける（ARC-007）。
class ScriptedFiles final : public FilePort
{
  public:
    using FilePort::write;

    void resolve_to(std::expected<FilePath, FileFailure> path)
    {
        resolved_ = std::move(path);
    }

    [[nodiscard]] FileWriteMode write_mode() const noexcept
    {
        return write_mode_;
    }

    // 最後の write が実体の名前を頼んだか（文書の保存だけが頼む・#2352）。
    [[nodiscard]] WriteNaming write_naming() const noexcept
    {
        return write_naming_;
    }

    [[nodiscard]] const std::string &resolve_input() const noexcept
    {
        return resolve_input_;
    }

    [[nodiscard]] std::expected<FilePath, FileFailure> resolve(const FilePath &path) override
    {
        resolve_input_ = std::string(path.text());
        return resolved_.value_or(std::expected<FilePath, FileFailure>{path});
    }
    void hold(Bytes content)
    {
        content_ = std::move(content);
    }

    // この経路だけ別の中身を返す（起動引数の複数のファイル）。無い経路は hold の中身を返す。
    void hold_at(std::string path, Bytes content)
    {
        by_path_.insert_or_assign(key_of(path), std::move(content));
    }

    // 別の綴り（junction・subst・8.3 名・UNC と割り当てたドライブ）で同じファイル。綴りが違っても
    // 中身・印・書いた中身を canonical で共有し、書くたびに中身と印が替わる（印は書いた大きさと
    // 通し番号）。same_file の答えは変えない（綴りで見分けられなかった形・#2202 のレビュー 1）。
    void alias(std::string spelling, std::string canonical)
    {
        aliases_.insert_or_assign(std::move(spelling), std::move(canonical));
    }

    // 書いた経路に添える実体の名前（#2352）。決めていない経路の書きは値なし。読みの実体の名前は
    // ScriptedDocumentReads::identity_at が決める。
    void identify_writes(std::string path, std::string identity)
    {
        write_identities_.insert_or_assign(std::move(path), std::move(identity));
    }

    // 文字列が違っても同じファイルと答える組（大文字と小文字の違いなど・ADR 0056 の決定 5）。
    void treat_as_same(std::string left, std::string right)
    {
        same_.emplace_back(std::move(left), std::move(right));
    }

    // 在るフォルダとして答える経路（root のブックマーク・ADR 0198 の決定 5）。ほかは無い。
    void hold_folder(std::string folder)
    {
        folders_.push_back(std::move(folder));
    }

    // folder_exists が呼ばれた回数（選んだときの 1 回だけ・一覧を作るときは呼ばない）。
    [[nodiscard]] std::size_t folder_checks() const noexcept
    {
        return folder_checks_;
    }

    // read が呼ばれた回数（同じファイルを開き直しても読み直さないことを見る）。
    [[nodiscard]] std::size_t reads() const noexcept
    {
        return reads_;
    }

    // stamp が答える印（ADR 0202 の決定 2）。時計は読まず、印は試験が決めた値。決めていない経路は
    // unreadable（保存の前の確かめは「分からない」として保存を続ける）。
    void hold_stamp(std::string path, std::expected<FileStamp, FileFailure> stamp)
    {
        stamps_.insert_or_assign(key_of(path), stamp);
    }

    // 次からの write が成功の値に添える印（書いた後の印）。添えた経路の stamp もこの値に替わる。
    void stamp_writes(std::optional<FileStamp> stamp) noexcept
    {
        write_stamp_ = stamp;
    }

    // stamp が呼ばれた回数（保存の前の確かめの 1 回だけ・決定 9）。
    [[nodiscard]] std::size_t stamp_checks() const noexcept
    {
        return stamp_checks_;
    }

    // write が呼ばれた回数（成功も失敗も数える）。
    [[nodiscard]] std::size_t writes() const noexcept
    {
        return writes_;
    }

    void refuse_writes(FileFailure failure)
    {
        write_failure_ = failure;
    }

    // この経路への write だけを断る（すべてのタブを書く道・#2202）。
    void refuse_writes_at(std::string path, FileFailure failure)
    {
        refused_at_.insert_or_assign(std::move(path), failure);
    }

    // 経路ごとの最後に書けた中身（書いていなければ値なし・#2202）。
    [[nodiscard]] std::optional<std::string> written_at(std::string_view path) const
    {
        const auto found = written_by_path_.find(key_of(path));
        return found == written_by_path_.end() ? std::nullopt : std::optional{found->second};
    }

    // 次からの write が例外を投げる（欠陥の替え玉・最後の砦の契約 #1625）。
    void throw_on_writes() noexcept
    {
        throws_on_write_ = true;
    }

    [[nodiscard]] const std::string &written() const noexcept
    {
        return written_;
    }

    [[nodiscard]] const std::vector<std::size_t> &written_segments() const noexcept
    {
        return written_segments_;
    }

    [[nodiscard]] const std::string &written_path() const noexcept
    {
        return written_path_;
    }

    [[nodiscard]] const std::string &read_path() const noexcept
    {
        return read_path_;
    }

    // application が渡してきた上限。値の正本が 1 つであることをテストが見る（ARC-001）。
    [[nodiscard]] std::size_t read_limit() const noexcept
    {
        return read_limit_;
    }

    // 替え玉は自分の中身を封印済みの列の span へ写す。この 1 回の複写は製品の経路に無い（ADR
    // 0141）。
    [[nodiscard]] std::expected<SealedBytes, FileFailure> read(const FilePath &path,
                                                               std::size_t maximum_bytes) override
    {
        read_path_ = std::string(path.text());
        read_limit_ = maximum_bytes;
        ++reads_;
        const auto found = by_path_.find(key_of(read_path_));
        const Bytes &held = found == by_path_.end() ? content_ : found->second;
        if (!held)
        {
            return std::unexpected(held.error());
        }
        const std::string_view source = held.value();
        // 本物の port と同じく、渡された上限を超える中身は読む前に断る（#792）。
        if (source.size() > maximum_bytes)
        {
            return std::unexpected(FileFailure::too_large);
        }
        return SealedBytes::filled(source.size(),
                                   [source](std::span<char> target) noexcept
                                   {
                                       std::copy_n(source.data(), target.size(), target.data());
                                       return target.size();
                                   });
    }

    [[nodiscard]] std::expected<WrittenFile, FileFailure>
    write(const FilePath &path, std::span<const std::string_view> parts, FileWriteMode mode,
          WriteNaming naming) override
    {
        ++writes_;
        write_mode_ = mode;
        write_naming_ = naming;
        if (throws_on_write_)
        {
            throw std::runtime_error("scripted write defect");
        }
        if (write_failure_.has_value())
        {
            return std::unexpected(write_failure_.value());
        }
        const auto refused = refused_at_.find(path.text());
        if (refused != refused_at_.end())
        {
            return std::unexpected(refused->second);
        }
        written_path_ = std::string(path.text());
        written_.clear();
        written_segments_.clear();
        for (const std::string_view part : parts)
        {
            written_.append(part);
            written_segments_.push_back(part.size());
        }
        const std::string key = key_of(written_path_);
        written_by_path_.insert_or_assign(key, written_);
        if (aliases_.contains(written_path_))
        {
            ++alias_writes_;
            const FileStamp fresh{written_.size(), 1000U + alias_writes_};
            by_path_.insert_or_assign(key, Bytes{written_});
            stamps_.insert_or_assign(key, fresh);
            return WrittenFile{fresh, identity_of(written_path_, naming)};
        }
        if (write_stamp_.has_value())
        {
            stamps_.insert_or_assign(key, write_stamp_.value());
        }
        return WrittenFile{write_stamp_, identity_of(written_path_, naming)};
    }

    [[nodiscard]] std::expected<FileStamp, FileFailure> stamp(const FilePath &path) const override
    {
        ++stamp_checks_;
        const auto found = stamps_.find(key_of(path.text()));
        if (found == stamps_.end())
        {
            return std::unexpected(FileFailure::unreadable);
        }
        return found->second;
    }

    [[nodiscard]] bool same_file(const FilePath &left, const FilePath &right) const override
    {
        if (left == right)
        {
            return true;
        }
        const std::pair<std::string, std::string> asked{left.text(), right.text()};
        return std::ranges::any_of(same_,
                                   [&asked](const auto &pair)
                                   {
                                       return pair == asked || (pair.first == asked.second &&
                                                                pair.second == asked.first);
                                   });
    }

    [[nodiscard]] bool folder_exists(const FilePath &folder) const override
    {
        ++folder_checks_;
        return std::ranges::find(folders_, folder.text()) != folders_.end();
    }

  private:
    // 本物の adapter と同じく、名前を頼んだ書き（文書の保存）だけに添える。
    [[nodiscard]] std::optional<FileIdentity> identity_of(std::string_view path,
                                                          WriteNaming naming) const
    {
        const auto found = write_identities_.find(path);
        if (naming == WriteNaming::skipped || found == write_identities_.end())
        {
            return std::nullopt;
        }
        return FileIdentity{FilePath::parse(found->second).value()};
    }

    [[nodiscard]] std::string key_of(std::string_view path) const
    {
        const auto found = aliases_.find(path);
        return found == aliases_.end() ? std::string(path) : found->second;
    }

    std::map<std::string, std::string, std::less<>> aliases_;
    std::map<std::string, std::string, std::less<>> write_identities_;
    std::size_t alias_writes_ = 0;
    std::vector<std::string> folders_;
    mutable std::size_t folder_checks_ = 0;
    Bytes content_{std::unexpected(FileFailure::not_found)};
    bool throws_on_write_ = false;
    std::optional<std::expected<FilePath, FileFailure>> resolved_;
    std::string resolve_input_;
    FileWriteMode write_mode_ = FileWriteMode::replace;
    WriteNaming write_naming_ = WriteNaming::skipped;
    std::optional<FileFailure> write_failure_;
    std::string written_;
    std::vector<std::size_t> written_segments_;
    std::string written_path_;
    std::string read_path_;
    std::size_t read_limit_ = 0;
    std::size_t reads_ = 0;
    std::map<std::string, Bytes, std::less<>> by_path_;
    std::vector<std::pair<std::string, std::string>> same_;
    std::map<std::string, std::expected<FileStamp, FileFailure>, std::less<>> stamps_;
    std::optional<FileStamp> write_stamp_;
    std::map<std::string, FileFailure, std::less<>> refused_at_;
    std::map<std::string, std::string, std::less<>> written_by_path_;
    mutable std::size_t stamp_checks_ = 0;
    std::size_t writes_ = 0;
};
} // namespace nenenib::tests
