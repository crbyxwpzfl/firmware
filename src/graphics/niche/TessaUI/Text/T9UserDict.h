#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace NicheGraphics::TessaUI::T9
{

class T9UserDictStorage
{
  public:
    virtual ~T9UserDictStorage() = default;
    virtual bool load(std::vector<std::string> &lines) = 0;
    virtual bool save(const std::vector<std::string> &lines) = 0;
};

class T9UserDict
{
  public:
    static constexpr size_t CAPACITY = 500;
    static constexpr size_t MAX_WORD_BYTES = 200;

    explicit T9UserDict(T9UserDictStorage *storage = nullptr);

    void load();
    bool save() const;
    bool learn(const std::string &word);
    const std::vector<std::string> &words() const;
    std::vector<std::string> exactMatches(const std::string &code) const;
    std::vector<std::string> prefixMatches(const std::string &code, size_t limit) const;

  private:
    bool addLoadedWord(const std::string &word);

    T9UserDictStorage *storage;
    std::vector<std::string> entries;
};

} // namespace NicheGraphics::TessaUI::T9
