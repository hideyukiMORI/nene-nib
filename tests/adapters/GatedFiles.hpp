#pragma once

#include "FileFailure.hpp"
#include "FilePath.hpp"
#include "FilePort.hpp"
#include "FileStamp.hpp"
#include "FileWriteMode.hpp"
#include "SealedBytes.hpp"

#include <cstddef>
#include <expected>
#include <optional>
#include <semaphore>
#include <span>
#include <string_view>

namespace nenenib::tests
{
// 書きを門で止めるファイルの port（#2049）。write は入ったことを合図してから門が開くのを待ち、
// 開いたら本物の port へ渡す。ワーカーの上で「走っている仕事」を作り、clear の上限で戻る道を
// 機械の速さに依らず縛るための替え玉。時計は読まない（待つのはセマフォだけ）。読みとほかの口は
// そのまま渡す。
class GatedFiles final : public application::FilePort
{
  public:
    explicit GatedFiles(application::FilePort &files) : files_(files) {}

    // write が 1 回入るまで待つ。
    void wait_entered()
    {
        entered_.acquire();
    }

    // 門を count 回ぶん開ける。
    void open(std::ptrdiff_t count)
    {
        gate_.release(count);
    }

    [[nodiscard]] std::expected<core::SealedBytes, application::FileFailure>
    read(const core::FilePath &path, std::size_t maximum_bytes) override
    {
        return files_.read(path, maximum_bytes);
    }

    [[nodiscard]] std::expected<application::WrittenFile, application::FileFailure>
    write(const core::FilePath &path, std::span<const std::string_view> parts,
          application::FileWriteMode mode, application::WriteNaming naming) override
    {
        entered_.release();
        gate_.acquire();
        return files_.write(path, parts, mode, naming);
    }

    [[nodiscard]] std::expected<core::FilePath, application::FileFailure>
    resolve(const core::FilePath &path) override
    {
        return files_.resolve(path);
    }

    [[nodiscard]] bool same_file(const core::FilePath &left,
                                 const core::FilePath &right) const override
    {
        return files_.same_file(left, right);
    }

    [[nodiscard]] bool folder_exists(const core::FilePath &folder) const override
    {
        return files_.folder_exists(folder);
    }

    [[nodiscard]] std::expected<application::FileStamp, application::FileFailure>
    stamp(const core::FilePath &path) const override
    {
        return files_.stamp(path);
    }

  private:
    application::FilePort &files_;
    std::counting_semaphore<> entered_{0};
    std::counting_semaphore<> gate_{0};
};
} // namespace nenenib::tests
