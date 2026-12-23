#include "support.h"
#include "autobright.h"

void setUp() {}
void tearDown() {}

static void run(int ms) {
  for (int t = 0; t < ms; t += 60) {
    autoBrightTick();
    host::nowMs += 60;
  }
}

void test_takes_the_location_from_home_assistant_and_fades_to_a_sun_level() {
  host::reset();
  gSettings.brightness = 200;
  gSettings.nightBright = 200;  // same level day and night: the result does not depend on when the test runs
  host::server = [](const std::string&) { return host::ok("{\"latitude\":40.4,\"longitude\":-3.7}"); };
  run(30000);
  TEST_ASSERT_TRUE(gSettings.hasLocation);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 40.4f, gSettings.latitude);

  gSettings.brightness = gSettings.nightBright = 100;
  run(30000);
  TEST_ASSERT_EQUAL_INT(100, host::brightness);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_takes_the_location_from_home_assistant_and_fades_to_a_sun_level);
  return UNITY_END();
}
