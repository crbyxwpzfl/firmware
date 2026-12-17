#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "mesh/Channels.h"
#include <array>
#include <deque>
#include <string>

namespace TessaUI
{

struct ChatMessage {
    uint32_t packetId = 0;
    std::string senderLong;
    std::string senderShort;
    std::string text;
    uint8_t ackStatus = 0;
    bool isOwn = false;
};

class ChatStore
{
  public:
    static constexpr size_t MessagesPerChannel = 30;
    void add(ChannelIndex channel, const ChatMessage &message);
    const std::deque<ChatMessage> &messages(ChannelIndex channel) const;
    size_t unread(ChannelIndex channel) const;
    void markRead(ChannelIndex channel);

  private:
    std::array<std::deque<ChatMessage>, MAX_NUM_CHANNELS> channelMessages;
    std::array<size_t, MAX_NUM_CHANNELS> unreadCounts{};
};

} // namespace TessaUI
#endif
