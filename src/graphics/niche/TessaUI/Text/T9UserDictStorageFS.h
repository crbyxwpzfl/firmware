#pragma once

#include "configuration.h" // defines ARCH_ESP32

#if defined(MESHTASTIC_INCLUDE_NICHE_GRAPHICS) && defined(ARCH_ESP32)

#include "T9UserDict.h"

namespace NicheGraphics::TessaUI::T9
{

class T9UserDictStorageFS : public T9UserDictStorage
{
  public:
    bool load(std::vector<std::string> &lines) override;
    bool save(const std::vector<std::string> &lines) override;
};

} // namespace NicheGraphics::TessaUI::T9

#endif
