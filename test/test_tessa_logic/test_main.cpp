#include "graphics/niche/TessaUI/Controller/ControllerLogic.h"
#include <unity.h>

using namespace TessaUI;

void setUp(void) {}
void tearDown(void) {}

static size_t measure(const std::string &text, void *)
{
    return text.size();
}

static void test_logical_key_rotation()
{
    const int physical[] = {3, 7, 11, 2, 6, 10, 1, 5, 9};
    for (int i = 0; i < 9; ++i)
        TEST_ASSERT_EQUAL_INT(i + 1, logicalKeyForPhysical(physical[i]));
    TEST_ASSERT_EQUAL_INT(0, logicalKeyForPhysical(4));
}

static void test_picker_contains_all_m1_entries_in_order()
{
    const auto &entries = letterPickerEntries();
    TEST_ASSERT_EQUAL_STRING(" ", entries.front().c_str());
    TEST_ASSERT_EQUAL_STRING("a", entries[1].c_str());
    TEST_ASSERT_EQUAL_STRING("z", entries[26].c_str());
    TEST_ASSERT_EQUAL_STRING("A", entries[27].c_str());
    TEST_ASSERT_EQUAL_STRING("0", entries[53].c_str());
    TEST_ASSERT_EQUAL_STRING("!", entries[66].c_str());
    TEST_ASSERT_EQUAL_STRING("del", entries[67].c_str());
    TEST_ASSERT_EQUAL_STRING("exit", entries[68].c_str());
    TEST_ASSERT_EQUAL_UINT(69, entries.size());
}

static void test_picker_apply_delete_and_exit()
{
    Controller controller;
    controller.setDraft("Hi");
    controller.handle({InputKind::WHEEL_PRESS});
    Action action = controller.handle({InputKind::WHEEL, 67});
    (void)action;
    controller.handle({InputKind::WHEEL_PRESS});
    TEST_ASSERT_EQUAL_STRING("H", controller.draft().c_str());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::PICK_LETTER), static_cast<int>(controller.state()));
}

static void test_picker_wraps_and_wheel_press_applies()
{
    Controller controller;
    controller.handle({InputKind::WHEEL_PRESS});
    controller.handle({InputKind::WHEEL, -1});
    TEST_ASSERT_EQUAL_STRING("exit", letterPickerEntries()[controller.pickerIndex()].c_str());
    Action action = controller.handle({InputKind::KEYPAD, 5});
    TEST_ASSERT_TRUE(action.exitPicker);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::BROWSE), static_cast<int>(controller.state()));
}

static void test_utf8_to_win1252()
{
    TEST_ASSERT_EQUAL_STRING("caf\xe9", utf8ToWin1252("caf\xc3\xa9").c_str());
    TEST_ASSERT_EQUAL_STRING("\x80", utf8ToWin1252("\xe2\x82\xac").c_str());
    TEST_ASSERT_EQUAL_STRING("?", utf8ToWin1252("\xf0\x9f\x8c\x99").c_str());
}

static void test_word_wrap_uses_supplied_metrics()
{
    auto lines = wrapWords("one two three", 7, measure, nullptr);
    TEST_ASSERT_EQUAL_UINT(2, lines.size());
    TEST_ASSERT_EQUAL_STRING("one two", lines[0].c_str());
    TEST_ASSERT_EQUAL_STRING("three", lines[1].c_str());
}

void setup()
{
    UNITY_BEGIN();
    RUN_TEST(test_logical_key_rotation);
    RUN_TEST(test_picker_contains_all_m1_entries_in_order);
    RUN_TEST(test_picker_apply_delete_and_exit);
    RUN_TEST(test_picker_wraps_and_wheel_press_applies);
    RUN_TEST(test_utf8_to_win1252);
    RUN_TEST(test_word_wrap_uses_supplied_metrics);
    UNITY_END();
}

void loop() {}
