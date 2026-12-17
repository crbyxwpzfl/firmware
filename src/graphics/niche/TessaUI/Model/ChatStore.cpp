#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "ChatStore.h"

namespace TessaUI
{

void ChatStore::add(ChannelIndex channel, const ChatMessage &message)
{
    if (channel >= channelMessages.size())
        return;
    auto &list = channelMessages[channel];
    list.push_back(message);
    if (list.size() > MessagesPerChannel)
        list.pop_front();
    if (!message.isOwn)
        ++unreadCounts[channel];
}

const std::deque<ChatMessage> &ChatStore::messages(ChannelIndex channel) const
{
    static const std::deque<ChatMessage> empty;
    return channel < channelMessages.size() ? channelMessages[channel] : empty;
}

size_t ChatStore::unread(ChannelIndex channel) const
{
    return channel < unreadCounts.size() ? unreadCounts[channel] : 0;
}

void ChatStore::markRead(ChannelIndex channel)
{
    if (channel < unreadCounts.size())
        unreadCounts[channel] = 0;
}

} // namespace TessaUI
#endif
