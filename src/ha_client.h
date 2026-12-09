#pragma once
#include <Arduino.h>

// Minimal Home Assistant REST client (http or https). All calls are blocking with a short timeout.
namespace ha {

struct Entity {
  String id, name, state, unit;
};

// GET /api/ + /api/config. ok = token accepted. msg = "HA 2025.1.0 (Casa)" or the error.
bool ping(const String& url, const String& token, String& msg);

// One entity state: raw state string, unit, friendly name. False on HTTP error or unavailable/unknown.
bool state(const String& url, const String& token, const String& entity, Entity& out);

// Numeric entities (sensor/input_number/number) as JSON array [{"id","name","state","unit"}], filtered by kind:
// "soc" (unit %), "power" (W, kW, MW) or "all". Likely-battery entities first. Returns false on failure.
bool listJson(const String& url, const String& token, const String& kind, String& json, int& count, String* err = nullptr);

// Devices that own at least one numeric sensor/number, as JSON [{"id","name","model"}] sorted by name.
bool devicesJson(const String& url, const String& token, String& json, String* err = nullptr);

// Numeric entities of one device ("none" = entities that belong to no device), JSON [{"id","name","state","unit"}].
bool deviceEntitiesJson(const String& url, const String& token, const String& deviceId, String& json,
                        String* err = nullptr);

// Home location from /api/config (latitude, longitude). False if unavailable.
bool location(const String& url, const String& token, double& lat, double& lon);

}  // namespace ha
