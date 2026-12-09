#include <unity.h>

#include "battery_view.h"

using namespace battery_view;

void setUp() {}
void tearDown() {}

void test_to_watts() {
  TEST_ASSERT_EQUAL_FLOAT(850.0f, toWatts(850.0f, "W"));
  TEST_ASSERT_EQUAL_FLOAT(1250.0f, toWatts(1.25f, "kW"));
  TEST_ASSERT_EQUAL_FLOAT(2000000.0f, toWatts(2.0f, "MW"));
  TEST_ASSERT_EQUAL_FLOAT(7.0f, toWatts(7.0f, ""));
  TEST_ASSERT_EQUAL_FLOAT(7.0f, toWatts(7.0f, nullptr));
}

void test_format_power() {
  char b[16];
  formatPower(850.0f, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("850 W", b);
  formatPower(-1250.0f, b, sizeof b);  // magnitude only
  TEST_ASSERT_EQUAL_STRING("1.25 kW", b);
  formatPower(999.4f, b, sizeof b);
  TEST_ASSERT_EQUAL_STRING("999 W", b);
}

void test_level_color_gradient() {
  Rgb red = levelColor(0.0f), amber = levelColor(40.0f), green = levelColor(75.0f);
  TEST_ASSERT_EQUAL_UINT8(220, red.r);
  TEST_ASSERT_EQUAL_UINT8(50, red.g);
  TEST_ASSERT_EQUAL_UINT8(235, amber.r);
  TEST_ASSERT_EQUAL_UINT8(160, amber.g);
  TEST_ASSERT_EQUAL_UINT8(40, green.r);
  TEST_ASSERT_EQUAL_UINT8(190, green.g);
  TEST_ASSERT_EQUAL_UINT8(40, levelColor(100.0f).r);   // stays green above the last stop
  TEST_ASSERT_EQUAL_UINT8(220, levelColor(-5.0f).r);   // clamped below
  Rgb mid = levelColor(20.0f);                          // halfway red -> amber
  TEST_ASSERT_TRUE(mid.g > 50 && mid.g < 160);
  TEST_ASSERT_EQUAL_UINT8(105, mid.g);
  // smooth: neighbouring percentages never jump more than a few units per channel
  for (int p = 0; p < 100; p++) {
    Rgb a = levelColor((float)p), c = levelColor((float)p + 1);
    TEST_ASSERT_TRUE(abs((int)a.r - (int)c.r) <= 8 && abs((int)a.g - (int)c.g) <= 8 && abs((int)a.b - (int)c.b) <= 8);
  }
}

void test_fill_top() {
  TEST_ASSERT_EQUAL_INT(240, fillTop(0.0f, 240));
  TEST_ASSERT_EQUAL_INT(120, fillTop(50.0f, 240));
  TEST_ASSERT_EQUAL_INT(0, fillTop(100.0f, 240));
  TEST_ASSERT_EQUAL_INT(0, fillTop(150.0f, 240));   // clamped
  TEST_ASSERT_EQUAL_INT(240, fillTop(-5.0f, 240));  // clamped
}

void test_units() {
  TEST_ASSERT_TRUE(isPercentUnit("%"));
  TEST_ASSERT_FALSE(isPercentUnit("W"));
  TEST_ASSERT_FALSE(isPercentUnit(nullptr));
  TEST_ASSERT_TRUE(isPowerUnit("W"));
  TEST_ASSERT_TRUE(isPowerUnit("kW"));
  TEST_ASSERT_TRUE(isPowerUnit("kw"));
  TEST_ASSERT_FALSE(isPowerUnit("kWh"));
  TEST_ASSERT_FALSE(isPowerUnit("%"));
}

void test_solar() {
  TEST_ASSERT_FALSE(showSolar(100.0f));
  TEST_ASSERT_TRUE(showSolar(100.5f));
  TEST_ASSERT_FALSE(showSolar(0.0f));
  TEST_ASSERT_FALSE(showSolar(-50.0f));
}

void test_wave_top() {
  TEST_ASSERT_EQUAL_INT(240, waveTop(10, 240, 240, 3.0f, 2.0f, 1000.0f));  // empty: flat
  TEST_ASSERT_EQUAL_INT(0, waveTop(10, 0, 240, 3.0f, 2.0f, 1000.0f));      // full: flat
  for (int x = 0; x < 240; x += 7) {
    int t = waveTop(x, 100, 240, 3.0f, 2.0f, 1234.0f);
    TEST_ASSERT_TRUE(t >= 97 && t <= 103);  // within amplitude
  }
  TEST_ASSERT_EQUAL_INT(0, waveTop(0, 1, 240, 50.0f, 0.0f, 0.0f, 4.71f));  // clamped at the top (sin = -1)
}

void test_bubbles_stay_in_liquid() {
  for (uint32_t t = 0; t < 20000; t += 137)
    for (int i = 0; i < 6; i++)
      for (int dir = -1; dir <= 1; dir += 2) {
        int y = bubbleY(i, t, 100, 240, dir);
        TEST_ASSERT_TRUE(y >= 100 && y < 240);
        int x = bubbleX(i, t, 240);
        TEST_ASSERT_TRUE(x >= 20 && x < 220);
      }
}

void test_bubbles_direction() {
  int up0 = bubbleY(0, 0, 100, 240, 1), up1 = bubbleY(0, 500, 100, 240, 1);
  TEST_ASSERT_TRUE(up1 < up0);  // rising: y decreases
  int dn0 = bubbleY(0, 0, 100, 240, -1), dn1 = bubbleY(0, 500, 100, 240, -1);
  TEST_ASSERT_TRUE(dn1 > dn0);  // sinking: y increases
  TEST_ASSERT_EQUAL_INT(239, bubbleY(0, 99999, 236, 240, 1));  // liquid too thin: parked
}

void test_link_dead() {
  TEST_ASSERT_FALSE(linkDead(100000, 0));
  TEST_ASSERT_TRUE(linkDead(120001, 0));
  TEST_ASSERT_FALSE(linkDead(120000, 0));
  TEST_ASSERT_FALSE(linkDead(5, 0xFFFFFFF0u));  // millis() wrapped: only 21 ms elapsed
}

void test_flow() {
  TEST_ASSERT_TRUE(flowOf(500.0f, false) == Flow::Charging);
  TEST_ASSERT_TRUE(flowOf(-500.0f, false) == Flow::Discharging);
  TEST_ASSERT_TRUE(flowOf(3.0f, false) == Flow::Idle);
  TEST_ASSERT_TRUE(flowOf(149.9f, false) == Flow::Idle);  // under 150 W: hidden
  TEST_ASSERT_TRUE(flowOf(-149.9f, false) == Flow::Idle);
  TEST_ASSERT_TRUE(flowOf(150.0f, false) == Flow::Charging);
  TEST_ASSERT_TRUE(flowOf(-150.0f, false) == Flow::Discharging);
  TEST_ASSERT_TRUE(flowOf(500.0f, true) == Flow::Discharging);  // inverted sensor
  TEST_ASSERT_TRUE(flowOf(-500.0f, true) == Flow::Charging);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_to_watts);
  RUN_TEST(test_format_power);
  RUN_TEST(test_level_color_gradient);
  RUN_TEST(test_fill_top);
  RUN_TEST(test_units);
  RUN_TEST(test_solar);
  RUN_TEST(test_wave_top);
  RUN_TEST(test_bubbles_stay_in_liquid);
  RUN_TEST(test_bubbles_direction);
  RUN_TEST(test_link_dead);
  RUN_TEST(test_flow);
  return UNITY_END();
}
