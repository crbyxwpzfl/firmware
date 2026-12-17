#pragma once

#include <cstddef>
#include <cstdint>

namespace TessaUI
{

enum class RefreshKind : uint8_t { FAST, FULL };

class RefreshScheduler
{
  public:
    bool frameChanged(const uint8_t *current, const uint8_t *previous, size_t size, bool hasPrevious) const;
    RefreshKind next(uint32_t now, uint32_t lastFullAt, uint32_t lastActivityAt) const;
    void started(RefreshKind kind);
    size_t fastCount() const { return fastCountSinceFull; }

  private:
    size_t fastCountSinceFull = 0;
};

} // namespace TessaUI
