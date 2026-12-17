#include "RefreshScheduler.h"

#include <cstring>

namespace TessaUI
{

bool RefreshScheduler::frameChanged(const uint8_t *current, const uint8_t *previous, size_t size, bool hasPrevious) const
{
    return !hasPrevious || memcmp(current, previous, size) != 0;
}

RefreshKind RefreshScheduler::next(uint32_t now, uint32_t lastFullAt, uint32_t lastActivityAt) const
{
    if (fastCountSinceFull >= 19 || (fastCountSinceFull >= 5 && now - lastFullAt >= 60000 && now - lastActivityAt >= 60000))
        return RefreshKind::FULL;
    return RefreshKind::FAST;
}

void RefreshScheduler::started(RefreshKind kind)
{
    if (kind == RefreshKind::FULL)
        fastCountSinceFull = 0;
    else
        ++fastCountSinceFull;
}

} // namespace TessaUI
