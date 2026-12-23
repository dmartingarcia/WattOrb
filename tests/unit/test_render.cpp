// Draws the real screens and checks pixels. With SIM_OUT=<dir> each one is also saved (README pictures).
#include <stdio.h>
#include <stdlib.h>
#include "support.h"
#include "battery.h"
#include "screens.h"

void setUp() {
  host::reset();
  parseScreens("[]");
  screenHome();
  gBattery = BatteryState();
}
void tearDown() {}

static const uint32_t BG = 0x0e1016;

static uint32_t at(int x, int y) {
  auto c = tft.readPixelRGB(x, y);
  return ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | c.b;
}
static bool near(uint32_t a, uint32_t b) {
  for (int s = 0; s <= 16; s += 8)
    if (abs((int)((a >> s) & 255) - (int)((b >> s) & 255)) > 8) return false;
  return true;
}
static int count(uint32_t rgb, int y0, int y1) {
  int n = 0;
  for (int y = y0; y < y1; y++)
    for (int x = 0; x < 240; x++) n += near(at(x, y), rgb);
  return n;
}
static void save(const char* name) {
  const char* dir = getenv("SIM_OUT");
  if (!dir) return;
  FILE* f = fopen((std::string(dir) + "/" + name + ".ppm").c_str(), "wb");
  TEST_ASSERT_NOT_NULL(f);
  fprintf(f, "P6\n240 240\n255\n");
  for (int y = 0; y < 240; y++)
    for (int x = 0; x < 240; x++) {
      uint32_t p = at(x, y);
      unsigned char c[3] = {(unsigned char)(p >> 16), (unsigned char)(p >> 8), (unsigned char)p};
      fwrite(c, 1, 3, f);
    }
  fclose(f);
}

static void battery(float pct, float power, float solar) {
  gBattery = {true, pct, true, power, true, solar};
  renderBattery();
}

// 44 frames, 80 ms apart, named <name>.<frame>: ppm2png.py joins them into an animated PNG.
static void animate(const char* name, float pct, float power, float solar) {
  if (!getenv("SIM_OUT")) return;
  for (int i = 0; i < 44; i++, host::nowMs += 80) {
    char frame[32];
    snprintf(frame, sizeof(frame), "%s.%02d", name, i);
    battery(pct, power, solar);
    save(frame);
  }
}

void test_no_data() {
  renderBattery();
  TEST_ASSERT_TRUE(near(at(5, 120), BG));
  save("nodata");
}

void test_liquid_follows_the_level() {
  battery(80, 0, 0);
  TEST_ASSERT_FALSE(near(at(5, 70), BG));
  TEST_ASSERT_TRUE(near(at(5, 30), BG));
  battery(10, 0, 0);
  TEST_ASSERT_TRUE(near(at(5, 180), BG));
  TEST_ASSERT_FALSE(near(at(5, 235), BG));
}

void test_arrow_colour_shows_the_direction() {
  const uint32_t green = 0x00e664, red = 0xff3c3c;
  battery(57, 1250, 2400);
  TEST_ASSERT_GREATER_THAN(50, count(green, 172, 216));
  animate("charging", 57, 1250, 2400);
  battery(33, -850, 0);
  TEST_ASSERT_GREATER_THAN(50, count(red, 172, 216));
  animate("discharging", 33, -850, 0);
}

void test_the_liquid_moves() {
  battery(50, 0, 0);
  int before = count(at(5, 235), 105, 135);
  uint32_t edge = at(60, 120);
  int changed = 0;
  for (int i = 0; i < 20; i++) {
    host::nowMs += 160;
    battery(50, 0, 0);
    changed += at(60, 120) != edge || count(at(5, 235), 105, 135) != before;
  }
  TEST_ASSERT_GREATER_THAN(0, changed);
}

void test_small_power_and_small_solar_are_hidden() {
  battery(57, 149, 100);
  TEST_ASSERT_EQUAL_INT(0, count(0x00e664, 172, 216));
  TEST_ASSERT_EQUAL_INT(0, count(0xffc828, 0, 60));
  save("idle");
  battery(92, 149, 500);
  TEST_ASSERT_GREATER_THAN(50, count(0xffc828, 0, 60));
}

void test_low_battery_is_red() {
  battery(8, -300, 0);
  TEST_ASSERT_GREATER_THAN(200, count(at(5, 235), 225, 240));
  TEST_ASSERT_TRUE((at(5, 235) >> 16) > ((at(5, 235) >> 8) & 255));
  animate("low", 8, -300, 0);
}

void test_battery_tick_reads_home_assistant() {
  gSettings.socEntity = "sensor.soc";
  gSettings.powerEntity = "sensor.pow";
  gSettings.invertPower = true;
  host::server = [](const std::string& r) {
    return host::asks(r, "/api/states/sensor.soc") ? host::entity("120", "%") : host::entity("1.5", "kW");
  };
  TEST_ASSERT_TRUE(batteryTick());
  TEST_ASSERT_EQUAL_FLOAT(100, gBattery.percent);
  TEST_ASSERT_EQUAL_FLOAT(-1500, gBattery.powerWatts);
  TEST_ASSERT_FALSE(gBattery.hasSolar);
  TEST_ASSERT_FALSE(batteryTick());  // not due yet
}

void test_silence_for_two_minutes_asks_for_a_restart() {
  gSettings.socEntity = "sensor.soc";
  host::server = nullptr;
  batteryTick();
  host::nowMs += 121000;
  batteryTick();
  TEST_ASSERT_TRUE(batteryNeedsRestart());
  host::server = [](const std::string&) { return host::ok("{}"); };
  host::nowMs += 6000;
  batteryTick();
  TEST_ASSERT_FALSE(batteryNeedsRestart());
}

void test_extra_screens() {
  parseScreens("[{\"t\":\"gauge\",\"n\":\"Salon\",\"e\":\"sensor.t\",\"min\":0,\"max\":40,\"c\":\"#00b4ff\"},"
               "{\"t\":\"number\",\"n\":\"Consumo\",\"e\":\"sensor.p\",\"max\":5000,\"c\":\"#ffb000\"}]");
  host::server = [](const std::string& r) {
    return host::asks(r, "/api/states/sensor.t") ? host::entity("21.5", "C") : host::entity("742", "W");
  };
  screenGo(1);
  renderCurrentScreen();
  TEST_ASSERT_GREATER_THAN(500, count(0x00b4ff, 0, 240));
  save("gauge");
  screenGo(2);
  renderCurrentScreen();
  TEST_ASSERT_GREATER_THAN(200, count(0xffb000, 60, 150));
  save("number");
}

int main() {
  tft.createSprite(240, 240);
  spr.setColorDepth(16);
  spr.createSprite(240, 240);
  UNITY_BEGIN();
  RUN_TEST(test_no_data);
  RUN_TEST(test_liquid_follows_the_level);
  RUN_TEST(test_arrow_colour_shows_the_direction);
  RUN_TEST(test_the_liquid_moves);
  RUN_TEST(test_small_power_and_small_solar_are_hidden);
  RUN_TEST(test_low_battery_is_red);
  RUN_TEST(test_battery_tick_reads_home_assistant);
  RUN_TEST(test_silence_for_two_minutes_asks_for_a_restart);
  RUN_TEST(test_extra_screens);
  return UNITY_END();
}
