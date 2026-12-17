#if defined(MESHTASTIC_INCLUDE_NICHE_GRAPHICS) && defined(ARCH_ESP32)

#include "T9UserDictStorageFS.h"

#include "FSCommon.h"
#include "SPILock.h"

namespace NicheGraphics::TessaUI::T9
{
namespace
{

constexpr const char *USER_DICT_PATH = "/tessa/userdict.txt";
constexpr size_t MAX_LINE_LENGTH = 200;

} // namespace

bool T9UserDictStorageFS::load(std::vector<std::string> &lines)
{
#ifdef FSCom
    lines.clear();
    concurrency::LockGuard guard(spiLock);
    if (!FSCom.exists(USER_DICT_PATH))
        return true;
    auto file = FSCom.open(USER_DICT_PATH, FILE_O_READ);
    if (!file)
        return false;

    std::string line;
    while (file.available()) {
        const int character = file.read();
        if (character < 0)
            break;
        if (character == '\n') {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty() && lines.size() < T9UserDict::CAPACITY)
                lines.push_back(line);
            line.clear();
        } else if (line.size() < MAX_LINE_LENGTH) {
            line.push_back(static_cast<char>(character));
        }
    }
    if (!line.empty() && lines.size() < T9UserDict::CAPACITY)
        lines.push_back(line);
    file.close();
    return true;
#else
    (void)lines;
    return false;
#endif
}

bool T9UserDictStorageFS::save(const std::vector<std::string> &lines)
{
#ifdef FSCom
    concurrency::LockGuard guard(spiLock);
    FSCom.mkdir("/tessa");
    auto file = FSCom.open(USER_DICT_PATH, FILE_O_WRITE);
    if (!file)
        return false;
    const size_t count = lines.size() < T9UserDict::CAPACITY ? lines.size() : T9UserDict::CAPACITY;
    for (size_t i = 0; i < count; ++i) {
        file.write(reinterpret_cast<const uint8_t *>(lines[i].data()), lines[i].size());
        file.write(static_cast<uint8_t>('\n'));
    }
    file.close();
    return true;
#else
    (void)lines;
    return false;
#endif
}

} // namespace NicheGraphics::TessaUI::T9

#endif
