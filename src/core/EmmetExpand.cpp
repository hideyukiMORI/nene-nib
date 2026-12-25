#include "EmmetExpand.hpp"

#include "EmmetParse.hpp"
#include "EmmetRender.hpp"
#include "EmmetResolve.hpp"

namespace nenenib::core
{
namespace
{
// 書けば必ず emmet_output_limit を越える木は、解く段（回数を広げた写し）の前に断る。下限で断るの
// で、通る列の出力は変わらず、断る列は書く段でも断られる列だけ。
[[nodiscard]] std::expected<EmmetNode, EmmetFailure> within_output_limit(EmmetNode root)
{
    if (emmet_output_floor(root) > emmet_output_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    return root;
}
} // namespace

std::expected<EmmetExpansion, EmmetFailure> emmet_expanded(const EmmetRequest &request)
{
    if (request.abbreviation.size() > emmet_abbreviation_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    return emmet_parsed(request.abbreviation, request.syntax)
        .and_then(within_output_limit)
        .and_then([&request](const EmmetNode &root)
                  { return emmet_resolved(root, request.wrapped); })
        .and_then([&request](const EmmetNode &root) { return emmet_rendered(root, request); });
}
} // namespace nenenib::core
