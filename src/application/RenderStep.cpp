#include "RenderStep.hpp"

#include <cstdint>

namespace nenenib::application
{
RenderStep render_step(RenderFault fault, std::uint32_t skipped_frames) noexcept
{
    switch (fault)
    {
    case RenderFault::device_lost:
        return RenderStep::recover;
    case RenderFault::other:
        return RenderStep::abandon;
    case RenderFault::frame_wait:
        break;
    }
    // 上限まで飛ばす。上限まで飛ばした後は 1 回だけ作り直し、作り直した後も立たなければ終わり。
    if (skipped_frames < frame_wait_skip_limit)
    {
        return RenderStep::skip_frame;
    }
    return skipped_frames == frame_wait_skip_limit ? RenderStep::recover : RenderStep::abandon;
}
} // namespace nenenib::application
