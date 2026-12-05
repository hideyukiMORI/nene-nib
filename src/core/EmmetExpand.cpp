#include "EmmetExpand.hpp"

#include "EmmetParse.hpp"
#include "EmmetRender.hpp"
#include "EmmetResolve.hpp"

namespace nenenib::core
{
std::expected<EmmetExpansion, EmmetFailure> emmet_expanded(const EmmetRequest &request)
{
    if (request.abbreviation.size() > emmet_abbreviation_limit)
    {
        return std::unexpected(EmmetFailure::too_large);
    }
    return emmet_parsed(request.abbreviation)
        .and_then([](const EmmetNode &root) { return emmet_resolved(root); })
        .transform([&request](const EmmetNode &root) { return emmet_rendered(root, request); });
}
} // namespace nenenib::core
