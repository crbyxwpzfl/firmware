#include <Arduino.h>
#include <unity.h>

#include "../../src/graphics/niche/TessaUI/Text/T9Draft.h"
#include "../../src/graphics/niche/TessaUI/Text/T9Engine.h"
#include "../../src/graphics/niche/TessaUI/Text/T9Keymap.h"
#include "../../src/graphics/niche/TessaUI/Text/T9UserDict.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace NicheGraphics::TessaUI::T9;

class FakeStorage : public T9UserDictStorage
{
  public:
    bool load(std::vector<std::string> &loaded) override
    {
        loaded = lines;
        return loadResult;
    }

    bool save(const std::vector<std::string> &saved) override
    {
        lines = saved;
        return saveResult;
    }

    std::vector<std::string> lines;
    bool loadResult = true;
    bool saveResult = true;
};

std::string generatedWord(unsigned int value)
{
    std::string word = "zzzz";
    for (unsigned int i = 0; i < 3; ++i) {
        word.push_back(static_cast<char>('a' + value % 26));
        value /= 26;
    }
    return word;
}

void test_keymap_and_apostrophes()
{
    TEST_ASSERT_EQUAL_CHAR('1', keyForChar('A'));
    TEST_ASSERT_EQUAL_CHAR('2', keyForChar('f'));
    TEST_ASSERT_EQUAL_CHAR('3', keyForChar('i'));
    TEST_ASSERT_EQUAL_CHAR('4', keyForChar('l'));
    TEST_ASSERT_EQUAL_CHAR('5', keyForChar('o'));
    TEST_ASSERT_EQUAL_CHAR('6', keyForChar('s'));
    TEST_ASSERT_EQUAL_CHAR('7', keyForChar('t'));
    TEST_ASSERT_EQUAL_CHAR('9', keyForChar('Z'));
    TEST_ASSERT_EQUAL_CHAR('\0', keyForChar('8'));
    TEST_ASSERT_EQUAL_STRING("32445", codeForWord("HELLO").c_str());
    TEST_ASSERT_EQUAL_STRING("2557", codeForWord("don't").c_str());
    TEST_ASSERT_EQUAL_STRING("2557", codeForWord("dont").c_str());
    TEST_ASSERT_EQUAL_STRING("", codeForWord("abc-").c_str());
}

void test_dictionary_exact_order_and_completions()
{
    T9Engine engine;
    TEST_ASSERT_TRUE(T9Engine::isDictionaryWord("hello"));
    std::vector<Suggestion> hello = engine.suggest("32445");
    TEST_ASSERT_EQUAL_STRING("32445", hello[0].text.c_str());
    bool foundHello = false;
    for (const Suggestion &suggestion : hello)
        foundHello |= suggestion.text == "hello" && suggestion.kind == SuggestionKind::WORD;
    TEST_ASSERT_TRUE(foundHello);

    std::vector<Suggestion> common = engine.suggest("3552");
    TEST_ASSERT_EQUAL_STRING("good", common[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("home", common[2].text.c_str());

    std::vector<Suggestion> completions = engine.suggest("324");
    bool foundHelloCompletion = false;
    for (const Suggestion &suggestion : completions)
        foundHelloCompletion |= suggestion.text == "hello" && suggestion.kind == SuggestionKind::COMPLETION;
    TEST_ASSERT_TRUE(foundHelloCompletion);
}

void test_short_prefix_is_capped_and_capitalized()
{
    T9Engine engine;
    const std::vector<Suggestion> shortPrefix = engine.suggest("2");
    TEST_ASSERT_EQUAL_STRING("2", shortPrefix.front().text.c_str());
    TEST_ASSERT_EQUAL_STRING("del", shortPrefix[shortPrefix.size() - 2].text.c_str());
    TEST_ASSERT_EQUAL_STRING("exit", shortPrefix.back().text.c_str());
    TEST_ASSERT_TRUE(shortPrefix.size() <= 15);

    T9Engine limited(nullptr, 3);
    TEST_ASSERT_EQUAL_UINT(6, limited.suggest("2").size());

    const std::vector<Suggestion> sentence = engine.suggest("32445", {true});
    TEST_ASSERT_EQUAL_STRING("Hello", sentence[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("hello", sentence[2].text.c_str());

    bool foundCapitalI = false;
    for (const Suggestion &suggestion : engine.suggest("3"))
        foundCapitalI |= suggestion.text == "I";
    TEST_ASSERT_TRUE(foundCapitalI);
}

void test_eight_zero_variants()
{
    T9Engine engine;
    const auto one = engine.suggest("8");
    TEST_ASSERT_EQUAL_STRING("8", one[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("0", one[1].text.c_str());

    const auto two = engine.suggest("88");
    TEST_ASSERT_EQUAL_STRING("88", two[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("00", two[1].text.c_str());
    TEST_ASSERT_EQUAL_STRING("08", two[2].text.c_str());
    TEST_ASSERT_EQUAL_STRING("80", two[3].text.c_str());

    const auto mixed = engine.suggest("18");
    TEST_ASSERT_EQUAL_STRING("18", mixed[0].text.c_str());
    TEST_ASSERT_EQUAL_STRING("10", mixed[1].text.c_str());

    const auto longRun = engine.suggest("888888888888");
    TEST_ASSERT_EQUAL_STRING("000000000000", longRun[1].text.c_str());
    TEST_ASSERT_EQUAL_UINT(11, longRun.size());
    for (size_t i = 1; i < longRun.size() - 2; ++i)
        TEST_ASSERT_EQUAL(SuggestionKind::NUMBER, longRun[i].kind);
}

void test_draft_commit_delete_and_raw_reopen()
{
    T9Engine engine;
    T9Draft draft;
    for (char digit : std::string("32445"))
        TEST_ASSERT_TRUE(draft.pressKey(digit));
    TEST_ASSERT_TRUE(draft.commit({"hello", SuggestionKind::WORD}));
    TEST_ASSERT_EQUAL_STRING("hello ", draft.text().c_str());
    TEST_ASSERT_TRUE(draft.sentenceStart() == false);
    TEST_ASSERT_TRUE(draft.commit({"exit", SuggestionKind::EXIT}));
    TEST_ASSERT_EQUAL_STRING("hello ", draft.text().c_str());

    for (char digit : std::string("4663"))
        TEST_ASSERT_TRUE(draft.pressKey(digit));
    TEST_ASSERT_TRUE(draft.commit({"good", SuggestionKind::WORD}));
    TEST_ASSERT_EQUAL_STRING("hello good ", draft.text().c_str());

    T9Draft::DeleteResult reopened = draft.del(engine);
    TEST_ASSERT_EQUAL_STRING("32445", reopened.activeDigits.c_str());
    TEST_ASSERT_EQUAL_STRING("hello", reopened.suggestions[reopened.highlightedIndex].text.c_str());
    TEST_ASSERT_EQUAL_STRING("hello ", draft.text().c_str());
    draft.del(engine);
    TEST_ASSERT_EQUAL_STRING("", draft.text().c_str());
    TEST_ASSERT_FALSE(draft.hasActiveToken());

    T9Draft raw;
    TEST_ASSERT_TRUE(raw.insertRaw("raw"));
    TEST_ASSERT_TRUE(raw.pressKey('2'));
    T9Draft::DeleteResult rawReopened = raw.del(engine);
    TEST_ASSERT_EQUAL_STRING("", rawReopened.activeDigits.c_str());
    TEST_ASSERT_EQUAL_UINT(3, rawReopened.suggestions.size());
    TEST_ASSERT_EQUAL_STRING("raw", rawReopened.suggestions[0].text.c_str());
    TEST_ASSERT_EQUAL(SuggestionKind::RAW, rawReopened.suggestions[0].kind);
    TEST_ASSERT_EQUAL_STRING("raw", raw.text().c_str());
    TEST_ASSERT_TRUE(raw.commit(rawReopened.suggestions[0]));
    TEST_ASSERT_EQUAL_STRING("raw", raw.text().c_str());
    raw.del(engine);
    TEST_ASSERT_EQUAL_STRING("", raw.text().c_str());
}

void test_byte_limit_counts_utf8_bytes()
{
    T9Draft draft(5);
    TEST_ASSERT_TRUE(draft.insertRaw("\xC3\xA9"));
    TEST_ASSERT_EQUAL_UINT(2, draft.utf8Bytes());
    TEST_ASSERT_TRUE(draft.insertRaw("abc"));
    TEST_ASSERT_EQUAL_UINT(5, draft.utf8Bytes());
    TEST_ASSERT_FALSE(draft.insertRaw("d"));
    TEST_ASSERT_EQUAL_UINT(5, draft.utf8Bytes());

    T9Draft wordLimit(4);
    TEST_ASSERT_TRUE(wordLimit.pressKey('3'));
    TEST_ASSERT_FALSE(wordLimit.commit({"word", SuggestionKind::WORD}));
    TEST_ASSERT_EQUAL_STRING("3", wordLimit.text().c_str());
}

void test_user_dictionary_learning_eviction_boost_and_storage()
{
    FakeStorage storage;
    T9UserDict users(&storage);
    TEST_ASSERT_FALSE(users.learn("hello"));
    TEST_ASSERT_FALSE(users.learn("bad-word"));
    TEST_ASSERT_FALSE(users.learn(std::string(T9UserDict::MAX_WORD_BYTES + 1, 'a')));
    TEST_ASSERT_TRUE(users.learn("Meshtastic"));
    const std::string code = codeForWord("Meshtastic");
    const std::vector<std::string> exact = users.exactMatches(code);
    TEST_ASSERT_EQUAL_UINT(1, exact.size());
    TEST_ASSERT_EQUAL_STRING("Meshtastic", exact[0].c_str());

    T9Engine engine(&users);
    const std::vector<Suggestion> boosted = engine.suggest(code);
    TEST_ASSERT_EQUAL_STRING("Meshtastic", boosted[1].text.c_str());
    TEST_ASSERT_EQUAL(SuggestionKind::USER, boosted[1].kind);

    TEST_ASSERT_TRUE(users.save());
    TEST_ASSERT_EQUAL_STRING("Meshtastic", storage.lines[0].c_str());
    T9UserDict loaded(&storage);
    loaded.load();
    TEST_ASSERT_EQUAL_UINT(1, loaded.words().size());
    TEST_ASSERT_EQUAL_STRING("Meshtastic", loaded.words()[0].c_str());

    for (unsigned int i = 0; i <= T9UserDict::CAPACITY; ++i)
        TEST_ASSERT_TRUE(users.learn(generatedWord(i)));
    TEST_ASSERT_EQUAL_UINT(T9UserDict::CAPACITY, users.words().size());
    TEST_ASSERT_EQUAL_STRING(generatedWord(T9UserDict::CAPACITY).c_str(), users.words().front().c_str());
    TEST_ASSERT_EQUAL_STRING(generatedWord(1).c_str(), users.words().back().c_str());
}

void test_suggest_microbenchmark()
{
    T9Engine engine;
    const auto start = std::chrono::steady_clock::now();
    size_t suggestionCount = 0;
    for (size_t i = 0; i < 1000; ++i)
        suggestionCount += engine.suggest("2").size();
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    char message[128];
    std::snprintf(message, sizeof(message), "T9 suggest(\"2\"): %lld us/1000 calls (%zu suggestions)",
                  static_cast<long long>(elapsed), suggestionCount);
    TEST_MESSAGE(message);
    TEST_ASSERT_TRUE(suggestionCount > 0);
}

void setUp(void) {}
void tearDown(void) {}

void setup()
{
    UNITY_BEGIN();
    RUN_TEST(test_keymap_and_apostrophes);
    RUN_TEST(test_dictionary_exact_order_and_completions);
    RUN_TEST(test_short_prefix_is_capped_and_capitalized);
    RUN_TEST(test_eight_zero_variants);
    RUN_TEST(test_draft_commit_delete_and_raw_reopen);
    RUN_TEST(test_byte_limit_counts_utf8_bytes);
    RUN_TEST(test_user_dictionary_learning_eviction_boost_and_storage);
    RUN_TEST(test_suggest_microbenchmark);
    exit(UNITY_END());
}

void loop() {}
