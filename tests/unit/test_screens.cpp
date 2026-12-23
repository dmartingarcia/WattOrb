#include "support.h"
#include "screens.h"

void setUp() {
  host::reset();
  parseScreens("[]");
  screenHome();
}
void tearDown() {}

static const char* TWO = "[{\"t\":\"gauge\",\"n\":\"Salon\",\"e\":\"sensor.t\",\"min\":0,\"max\":40,\"c\":\"#ff0000\"},"
                         "{\"t\":\"number\",\"e\":\"sensor.p\"}]";

void test_parse_and_round_trip() {
  TEST_ASSERT_TRUE(parseScreens(TWO));
  TEST_ASSERT_EQUAL_INT(2, gScreenCount);
  TEST_ASSERT_EQUAL_UINT32(0xff0000, gScreens[0].color);
  TEST_ASSERT_EQUAL_UINT32(0x00b4ff, gScreens[1].color);
  String json = screensJson();
  parseScreens("[]");
  TEST_ASSERT_TRUE(parseScreens(json));
  TEST_ASSERT_EQUAL_STRING("Salon", gScreens[0].name);
}

void test_bad_config_is_rejected_and_keeps_the_old_one() {
  parseScreens(TWO);
  String err;
  TEST_ASSERT_FALSE(parseScreens("{}", &err));
  TEST_ASSERT_FALSE(parseScreens("[{\"n\":\"x\"}]", &err));
  TEST_ASSERT_FALSE(parseScreens("[{\"e\":\"sensor.a\",\"min\":5,\"max\":5}]", &err));
  TEST_ASSERT_FALSE(parseScreens("[{},{},{},{},{},{},{}]", &err));
  TEST_ASSERT_EQUAL_INT(2, gScreenCount);
}

void test_saved_to_nvs() {
  parseScreens(TWO);
  saveScreens();
  parseScreens("[]");
  loadScreens();
  TEST_ASSERT_EQUAL_INT(2, gScreenCount);
}

void test_navigation_wraps() {
  parseScreens(TWO);
  screenNext(-1);
  TEST_ASSERT_EQUAL_INT(2, screenIndex());
  screenNext(1);
  TEST_ASSERT_TRUE(screenIsHome());
}

void test_removing_screens_goes_home() {
  parseScreens(TWO);
  screenGo(2);
  parseScreens("[]");
  TEST_ASSERT_TRUE(screenIsHome());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_parse_and_round_trip);
  RUN_TEST(test_bad_config_is_rejected_and_keeps_the_old_one);
  RUN_TEST(test_saved_to_nvs);
  RUN_TEST(test_navigation_wraps);
  RUN_TEST(test_removing_screens_goes_home);
  return UNITY_END();
}
