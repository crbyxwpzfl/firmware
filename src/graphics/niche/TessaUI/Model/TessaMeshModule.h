#pragma once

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
