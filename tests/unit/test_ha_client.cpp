#include "support.h"
#include "ha_client.h"

using host::asks;

void setUp() { host::reset(); }
void tearDown() {}

static const String URL = "http://ha.local:8123";

void test_state_sends_token_and_reads_value_and_unit() {
  host::server = [](const std::string&) { return host::entity("57", "%"); };
  ha::Entity e;
  TEST_ASSERT_TRUE(ha::state(URL, "TOKEN", "sensor.soc", e));
  TEST_ASSERT_EQUAL_STRING("57", e.state.c_str());
  TEST_ASSERT_EQUAL_STRING("%", e.unit.c_str());
  const std::string& r = host::requests.at(0);
  TEST_ASSERT_TRUE(r.rfind("ha.local:8123\n", 0) == 0);
  TEST_ASSERT_TRUE(asks(r, "/api/states/sensor.soc"));
  TEST_ASSERT_TRUE(r.find("Authorization: Bearer TOKEN\r\n") != std::string::npos);
}

void test_state_rejects_unavailable_and_errors() {
  ha::Entity e;
  host::server = [](const std::string&) { return host::entity("unavailable", "%"); };
  TEST_ASSERT_FALSE(ha::state(URL, "T", "sensor.a", e));
  host::server = [](const std::string&) { return host::status(404); };
  TEST_ASSERT_FALSE(ha::state(URL, "T", "sensor.a", e));
  host::server = nullptr;
  TEST_ASSERT_FALSE(ha::state(URL, "T", "sensor.a", e));
}

void test_https_is_refused_without_connecting() {
  host::server = [](const std::string&) { return host::entity("1", "%"); };
  ha::Entity e;
  TEST_ASSERT_FALSE(ha::state("https://ha.local", "T", "sensor.a", e));
  TEST_ASSERT_EQUAL_UINT(0, host::requests.size());
}

void test_ping_explains_a_bad_token() {
  host::server = [](const std::string&) { return host::status(401); };
  String msg;
  TEST_ASSERT_FALSE(ha::ping(URL, "bad", msg));
  TEST_ASSERT_EQUAL_STRING("Token rechazado (401)", msg.c_str());
}

void test_list_filters_by_unit_and_puts_battery_first() {
  host::server = [](const std::string&) {
    return host::ok(
        "[{\"entity_id\":\"sensor.room\",\"state\":\"40\",\"attributes\":{\"unit_of_measurement\":\"%\"}},"
        "{\"entity_id\":\"sensor.temp\",\"state\":\"21\",\"attributes\":{\"unit_of_measurement\":\"C\"}},"
        "{\"entity_id\":\"light.x\",\"state\":\"1\",\"attributes\":{\"unit_of_measurement\":\"%\"}},"
        "{\"entity_id\":\"sensor.battery_soc\",\"state\":\"88\",\"attributes\":{\"unit_of_measurement\":\"%\"}}]");
  };
  String json, err;
  int count = 0;
  TEST_ASSERT_TRUE(ha::listJson(URL, "T", "soc", json, count, &err));
  TEST_ASSERT_EQUAL_INT(2, count);
  std::string j = json.c_str();
  TEST_ASSERT_TRUE(j.find("sensor.battery_soc") < j.find("sensor.room"));
  TEST_ASSERT_TRUE(j.find("sensor.temp") == std::string::npos);
}

void test_device_id_cannot_inject_into_the_template() {
  host::server = [](const std::string&) { return host::ok("[]"); };
  String json, err;
  TEST_ASSERT_FALSE(ha::deviceEntitiesJson(URL, "T", "abc' }}{{ 1", json, &err));
  TEST_ASSERT_EQUAL_UINT(0, host::requests.size());
  TEST_ASSERT_TRUE(ha::deviceEntitiesJson(URL, "T", "0af3", json, &err));
}

void test_location() {
  host::server = [](const std::string&) { return host::ok("{\"latitude\":40.4,\"longitude\":-3.7}"); };
  double lat = 0, lon = 0;
  TEST_ASSERT_TRUE(ha::location(URL, "T", lat, lon));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 40.4f, (float)lat);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, -3.7f, (float)lon);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_state_sends_token_and_reads_value_and_unit);
  RUN_TEST(test_state_rejects_unavailable_and_errors);
  RUN_TEST(test_https_is_refused_without_connecting);
  RUN_TEST(test_ping_explains_a_bad_token);
  RUN_TEST(test_list_filters_by_unit_and_puts_battery_first);
  RUN_TEST(test_device_id_cannot_inject_into_the_template);
  RUN_TEST(test_location);
  return UNITY_END();
}
