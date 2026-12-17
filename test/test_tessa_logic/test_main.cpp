#include "graphics/niche/TessaUI/Controller/ControllerLogic.h"
#include "graphics/niche/TessaUI/Display/RefreshScheduler.h"
#include "graphics/niche/TessaUI/Input/Keymap.h"
#include "graphics/niche/TessaUI/Text/TextUtil.h"
// Native builds exclude src/graphics/niche/, so the T9 sources used by the Controller are compiled here
#include "graphics/niche/TessaUI/Text/T9Draft.cpp"
#include "graphics/niche/TessaUI/Text/T9Engine.cpp"
#include "graphics/niche/TessaUI/Text/T9UserDict.cpp"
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
    const int physical[] = {9, 5, 1, 10, 6, 2, 11, 7, 3};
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
    controller.handle({InputKind::BUTTON2});
    controller.handle({InputKind::WHEEL_PRESS});
    for (int i = 0; i < 67; ++i)
        controller.handle({InputKind::WHEEL, 1});
    controller.handle({InputKind::WHEEL_PRESS});
    TEST_ASSERT_EQUAL_STRING("H", controller.draft().c_str());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::PICK_LETTER), static_cast<int>(controller.state()));
}

static void test_picker_wraps_and_wheel_press_applies()
{
    Controller controller;
    controller.handle({InputKind::BUTTON2});
    controller.handle({InputKind::WHEEL_PRESS});
    controller.handle({InputKind::WHEEL, -1});
    TEST_ASSERT_EQUAL_STRING("exit", letterPickerEntries()[controller.pickerIndex()].c_str());
    Action action = controller.handle({InputKind::WHEEL_PRESS});
    TEST_ASSERT_TRUE(action.exitPicker);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::BROWSE), static_cast<int>(controller.state()));
}

// With T9, keypad keys in the input field are digits: they start a T9 word instead of moving focus
static void test_picker_keys_start_t9()
{
    t9::T9Engine engine;
    Controller controller;
    controller.setEngine(&engine);
    controller.handle({InputKind::BUTTON2});
    controller.handle({InputKind::WHEEL_PRESS});
    controller.handle({InputKind::KEYPAD, 8});
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::T9), static_cast<int>(controller.state()));
    TEST_ASSERT_EQUAL_STRING("8", controller.pendingDigits().c_str());
}

static void test_controller_channel_focus_and_send()
{
    Controller controller;
    controller.setChannelCount(2);
    controller.handle({InputKind::KEYPAD, 6});
    TEST_ASSERT_EQUAL_UINT(1, controller.channel());
    controller.handle({InputKind::KEYPAD, 8});
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::EDIT), static_cast<int>(controller.state()));
    controller.setDraft("hello");
    Action action = controller.handle({InputKind::BUTTON2});
    TEST_ASSERT_TRUE(action.send);
    controller.sent();
    TEST_ASSERT_EQUAL_STRING("", controller.draft().c_str());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(ScreenState::BROWSE), static_cast<int>(controller.state()));
}

static void test_utf8_to_win1252()
{
    TEST_ASSERT_EQUAL_STRING("caf\xe9", utf8ToWin1252("caf\xc3\xa9").c_str());
    TEST_ASSERT_EQUAL_STRING("\x80", utf8ToWin1252("\xe2\x82\xac").c_str());
    TEST_ASSERT_EQUAL_STRING("?", utf8ToWin1252("\xf0\x9f\x8c\x99").c_str());
    TEST_ASSERT_EQUAL_STRING("??", utf8ToWin1252("\xc0\xaf").c_str());
}

static void test_utf8_truncation_preserves_character_boundary()
{
    const std::string text = std::string(199, 'a') + "\xe2\x82\xac";
    TEST_ASSERT_EQUAL_UINT(199, utf8SafePrefixLength(text, 200));
    TEST_ASSERT_EQUAL_UINT(202, utf8SafePrefixLength(text, 202));
}

static void test_word_wrap_uses_supplied_metrics()
{
    auto lines = wrapWords("one two three", 7, measure, nullptr);
    TEST_ASSERT_EQUAL_UINT(2, lines.size());
    TEST_ASSERT_EQUAL_STRING("one two", lines[0].c_str());
    TEST_ASSERT_EQUAL_STRING("three", lines[1].c_str());
}

static void test_refresh_scheduler_full_policy_and_frame_diff()
{
    RefreshScheduler scheduler;
    const uint8_t frame[] = {1, 2, 3};
    TEST_ASSERT_FALSE(scheduler.frameChanged(frame, frame, sizeof(frame), true));
    const uint8_t changed[] = {1, 2, 4};
    TEST_ASSERT_TRUE(scheduler.frameChanged(changed, frame, sizeof(frame), true));
    scheduler.started(RefreshKind::FAST);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(RefreshKind::FAST), static_cast<int>(scheduler.next(60000, 0, 0)));
    for (int i = 1; i < 19; ++i)
        scheduler.started(RefreshKind::FAST);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(RefreshKind::FULL), static_cast<int>(scheduler.next(19000, 0, 19000)));
    scheduler.started(RefreshKind::FULL);
    TEST_ASSERT_EQUAL_UINT(0, scheduler.fastCount());
    for (int i = 0; i < 5; ++i)
        scheduler.started(RefreshKind::FAST);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(RefreshKind::FULL), static_cast<int>(scheduler.next(60000, 0, 0)));
}

void setup()
{
    UNITY_BEGIN();
    RUN_TEST(test_logical_key_rotation);
    RUN_TEST(test_picker_contains_all_m1_entries_in_order);
    RUN_TEST(test_picker_apply_delete_and_exit);
    RUN_TEST(test_picker_wraps_and_wheel_press_applies);
    RUN_TEST(test_picker_keys_start_t9);
    RUN_TEST(test_controller_channel_focus_and_send);
    RUN_TEST(test_utf8_to_win1252);
    RUN_TEST(test_utf8_truncation_preserves_character_boundary);
    RUN_TEST(test_word_wrap_uses_supplied_metrics);
    RUN_TEST(test_refresh_scheduler_full_policy_and_frame_diff);
    exit(UNITY_END());
}

void loop() {}
