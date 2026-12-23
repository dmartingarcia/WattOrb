#include "support.h"
#include "url.h"

void setUp() { host::reset(); }
void tearDown() {}

void test_defaults_on_an_empty_device() {
  loadSettings();
  TEST_ASSERT_EQUAL_STRING("sensor.battery_soc", gSettings.socEntity.c_str());
  TEST_ASSERT_EQUAL_UINT8(200, gSettings.brightness);
  TEST_ASSERT_TRUE(gSettings.autoBright);
  TEST_ASSERT_FALSE(gSettings.configured());
}

void test_save_load_and_clear() {
  gSettings.ssid = "casa";
  gSettings.invertPower = true;
  gSettings.nightBright = 7;
  saveSettings();
  gSettings = Settings();
  loadSettings();
  TEST_ASSERT_EQUAL_STRING("casa", gSettings.ssid.c_str());
  TEST_ASSERT_TRUE(gSettings.invertPower);
  TEST_ASSERT_EQUAL_UINT8(7, gSettings.nightBright);
  TEST_ASSERT_TRUE(gSettings.configured());
  clearSettings();
  gSettings = Settings();
  loadSettings();
  TEST_ASSERT_FALSE(gSettings.configured());
}

void test_device_code_is_eight_digits_from_the_mac() {
  ESP.mac = 1234;
  TEST_ASSERT_EQUAL_STRING("00001234", deviceCode().c_str());
}

void test_normalize_url() {
  TEST_ASSERT_EQUAL_STRING("http://ha.local:8123", normalizeHaUrl("  ha.local:8123/ ").c_str());
  TEST_ASSERT_EQUAL_STRING("http://ha", normalizeHaUrl("http://ha//").c_str());
  TEST_ASSERT_EQUAL_STRING("", normalizeHaUrl("  ").c_str());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_defaults_on_an_empty_device);
  RUN_TEST(test_save_load_and_clear);
  RUN_TEST(test_device_code_is_eight_digits_from_the_mac);
  RUN_TEST(test_normalize_url);
  return UNITY_END();
}
