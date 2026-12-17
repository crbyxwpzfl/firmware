#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "TessaMeshModule.h"

#include "../TessaUI.h"
#include "../Text/TextUtil.h"
#include "mesh/MeshService.h"
#include "mesh/NodeDB.h"
#include "mesh/Router.h"
#include <algorithm>
#include <cstring>

namespace TessaUI
{

TessaMeshModule::TessaMeshModule() : SinglePortModule("tessa-chat", meshtastic_PortNum_TEXT_MESSAGE_APP)
{
    isPromiscuous = true;
}

ProcessMessage TessaMeshModule::handleReceived(const meshtastic_MeshPacket &packet)
{
    if (!isBroadcast(packet.to) || packet.decoded.payload.size == 0)
        return ProcessMessage::CONTINUE;

    ChatMessage message;
    message.packetId = packet.id;
    message.text.assign(reinterpret_cast<const char *>(packet.decoded.payload.bytes), packet.decoded.payload.size);
    if (nodeDB) {
        const auto *node = nodeDB->getMeshNode(packet.from);
        if (node) {
            message.senderLong = node->user.long_name;
            message.senderShort = node->user.short_name;
        }
    }
    if (message.senderLong.empty())
        message.senderLong = "Unknown";
    UI::addIncoming(packet.channel, message);
    return ProcessMessage::CONTINUE;
}

bool TessaMeshModule::sendText(ChannelIndex channel, const std::string &text)
{
    if (!router || !service || text.empty() || channel >= channels.getNumChannels())
        return false;
    const size_t payloadSize = utf8SafePrefixLength(text, 200);
    meshtastic_MeshPacket *packet = router->allocForSending();
    packet->decoded.portnum = meshtastic_PortNum_TEXT_MESSAGE_APP;
    packet->to = NODENUM_BROADCAST;
    packet->channel = channel;
    packet->want_ack = true;
    packet->decoded.payload.size = payloadSize;
    memcpy(packet->decoded.payload.bytes, text.data(), payloadSize);
    const uint32_t packetId = packet->id;
    service->sendToMesh(packet, RX_SRC_LOCAL, true);

    ChatMessage message;
    message.packetId = packetId;
    message.senderLong = owner.long_name;
    message.senderShort = owner.short_name;
    message.text.assign(text.data(), payloadSize);
    message.ackStatus = 0;
    message.isOwn = true;
    UI::addIncoming(channel, message);
    return true;
}

namespace
{
TessaMeshModule tessaMeshModule;
}

} // namespace TessaUI
#endif
