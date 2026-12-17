#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "mesh/SinglePortModule.h"
#include <string>

namespace TessaUI
{

class TessaMeshModule : public SinglePortModule
{
  public:
    TessaMeshModule();
    ProcessMessage handleReceived(const meshtastic_MeshPacket &packet) override;
    static bool sendText(ChannelIndex channel, const std::string &text);
};

} // namespace TessaUI
#endif
