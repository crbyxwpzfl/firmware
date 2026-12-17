#include "configuration.h" // defines ARCH_ESP32

#if defined(MESHTASTIC_INCLUDE_NICHE_GRAPHICS) && defined(ARCH_ESP32)

#include "T9UserDictStorageFS.h"

#include "FSCommon.h"
#include "SPILock.h"

namespace NicheGraphics::TessaUI::T9
{
namespace
{

constexpr const char *USER_DICT_PATH = "/tessa/userdict.txt";
constexpr size_t MAX_LINE_BUFFER = T9UserDict::MAX_WORD_BYTES + 1;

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
    bool tooLong = false;
    auto addLine = [&]() {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!tooLong && !line.empty() && line.size() <= T9UserDict::MAX_WORD_BYTES && lines.size() < T9UserDict::CAPACITY)
            lines.push_back(line);
        line.clear();
        tooLong = false;
    };
    while (file.available()) {
        const int character = file.read();
        if (character < 0)
            break;
        if (character == '\n') {
            addLine();
        } else if (line.size() < MAX_LINE_BUFFER) {
            line.push_back(static_cast<char>(character));
        } else {
            tooLong = true;
        }
    }
    addLine();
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
    for (const std::string &line : lines) {
        if (line.size() > T9UserDict::MAX_WORD_BYTES || line.find_first_of("\r\n") != std::string::npos)
            return false;
    }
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
