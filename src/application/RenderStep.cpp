#include "RenderNext.hpp"

#include <cstdint>
#include <limits>

namespace nenenib::application
{
RenderNext render_step(RenderFault fault, std::uint32_t skipped_frames) noexcept
{
    switch (fault)
    {
    case RenderFault::device_lost:
        return RenderNext{RenderStep::recover, skipped_frames};
    case RenderFault::other:
        return RenderNext{RenderStep::abandon, skipped_frames};
    case RenderFault::frame_wait:
        break;
    }
    // この frame も数に入れる（最大値で止める）。上限まで飛ばした後は 1 回だけ作り直し、作り直した
    // 後も立たなければ終わり。
    const std::uint32_t next = skipped_frames == std::numeric_limits<std::uint32_t>::max()
                                   ? skipped_frames
                                   : skipped_frames + 1U;
    if (skipped_frames < frame_wait_skip_limit)
    {
        return RenderNext{RenderStep::skip_frame, next};
    }
    return RenderNext{
        skipped_frames == frame_wait_skip_limit ? RenderStep::recover : RenderStep::abandon, next};
}
} // namespace nenenib::application
