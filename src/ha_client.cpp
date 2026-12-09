#include "ha_client.h"
#include <ArduinoJson.h>
#include <WiFiClient.h>
#include "battery_view.h"

namespace ha {

// Minimal HTTP/1.0 client over a plain WiFiClient (LAN, http only). Replaces HTTPClient, which drags the whole
// TLS stack into the image. HTTP/1.0 makes Home Assistant answer without chunking, so the body streams as is.
class Http {
 public:
  void setTimeout(int ms) { to_ = ms; }
  void useHTTP10(bool) {}
  bool begin(WiFiClient& c, const String& url) {
    c_ = &c;
    if (!url.startsWith("http://")) return false;
    int slash = url.indexOf('/', 7);
    String hp = slash < 0 ? url.substring(7) : url.substring(7, slash);
    path_ = slash < 0 ? String("/") : url.substring(slash);
    int colon = hp.indexOf(':');
    host_ = colon < 0 ? hp : hp.substring(0, colon);
    port_ = colon < 0 ? 80 : hp.substring(colon + 1).toInt();
    return host_.length() > 0 && port_ > 0;
  }
  void addHeader(const String& k, const String& v) { hdr_ += k + ": " + v + "\r\n"; }
  int GET() { return send("GET", ""); }
  int POST(const String& body) { return send("POST", body); }
  Stream& getStream() { return *c_; }
  String getString() {
    String s;
    uint32_t t0 = millis();
    while ((c_->connected() || c_->available()) && millis() - t0 < (uint32_t)to_) {
      while (c_->available()) { s += (char)c_->read(); t0 = millis(); }
      delay(1);
    }
    return s;
  }
  void end() { c_->stop(); }

 private:
  int send(const char* method, const String& body) {
    c_->setTimeout(to_);
    if (!c_->connect(host_.c_str(), port_, to_)) return -1;
    c_->print(String(method) + " " + path_ + " HTTP/1.0\r\nHost: " + host_ + "\r\nConnection: close\r\n" + hdr_);
    if (body.length()) c_->print("Content-Length: " + String(body.length()) + "\r\n");
    c_->print("\r\n");
    if (body.length()) c_->print(body);
    String line = c_->readStringUntil('\n');
    int sp = line.indexOf(' ');
    if (sp < 0) return -1;
    int code = line.substring(sp + 1, sp + 4).toInt();
    for (;;) {  // skip the headers
      line = c_->readStringUntil('\n');
      if (line.length() == 0) return -1;  // timeout
      if (line == "\r") break;
    }
    return code;
  }
  WiFiClient* c_ = nullptr;
  String host_, path_, hdr_;
  int port_ = 80, to_ = 6000;
};

// Fetches `url + path`. HTTP/1.0 so Home Assistant answers without chunked encoding (streams straight into ArduinoJson).
static int get(const String& url, const String& token, const String& path, JsonDocument& doc, const JsonDocument* filter) {
  Http http;
  http.setTimeout(6000);
  http.useHTTP10(true);
  WiFiClient plain;
  String full = url + path;
  bool ok;
  ok = !full.startsWith("https://") && http.begin(plain, full);  // plain http only (LAN)
  if (!ok) return -1;
  http.addHeader("Authorization", "Bearer " + token);
  int code = http.GET();
  if (code == 200) {
    DeserializationError err = filter ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
                                      : deserializeJson(doc, http.getStream());
    if (err) code = -2;
  }
  http.end();
  return code;
}

static String describe(int code) {
  if (code == 401) return "Token rechazado (401)";
  if (code == 404) return "No es Home Assistant en esa URL (404)";
  if (code == -2) return "Respuesta no valida";
  if (code < 0) return "No se pudo conectar (revisa URL y puerto)";
  return "Error HTTP " + String(code);
}

bool ping(const String& url, const String& token, String& msg) {
  JsonDocument doc;
  int code = get(url, token, "/api/config", doc, nullptr);
  if (code != 200) {
    msg = describe(code);
    return false;
  }
  msg = "HA " + String((const char*)(doc["version"] | "?")) + " (" + String((const char*)(doc["location_name"] | "")) + ")";
  return true;
}

bool state(const String& url, const String& token, const String& entity, Entity& out) {
  JsonDocument filter;
  filter["state"] = true;
  filter["attributes"]["unit_of_measurement"] = true;
  filter["attributes"]["friendly_name"] = true;
  JsonDocument doc;
  if (get(url, token, "/api/states/" + entity, doc, &filter) != 200) return false;
  out.id = entity;
  out.state = String((const char*)(doc["state"] | ""));
  out.unit = String((const char*)(doc["attributes"]["unit_of_measurement"] | ""));
  out.name = String((const char*)(doc["attributes"]["friendly_name"] | entity.c_str()));
  return out.state.length() && out.state != "unavailable" && out.state != "unknown";
}

static bool numeric(const char* s) {
  if (!s || !*s) return false;
  char* e = nullptr;
  strtof(s, &e);
  return e != s && *e == 0;
}

// Streams /api/states one entity at a time (constant memory: a big HA has hundreds of entities, far more than the
// ESP32-C3 can hold as a JSON tree). Candidates are written straight into the output string.
bool listJson(const String& url, const String& token, const String& kind, String& json, int& count, String* err) {
  Http http;
  http.setTimeout(8000);
  http.useHTTP10(true);
  WiFiClient plain;
  String full = url + "/api/states";
  bool ok;
  ok = !full.startsWith("https://") && http.begin(plain, full);  // plain http only (LAN)
  auto bad = [&](const String& m) {
    if (err) *err = m;
    http.end();
    return false;
  };
  if (!ok) return bad("URL no valida");
  http.addHeader("Authorization", "Bearer " + token);
  int code = http.GET();
  if (code != 200) return bad(describe(code));

  JsonDocument filter;
  filter["entity_id"] = true;
  filter["state"] = true;
  filter["attributes"]["unit_of_measurement"] = true;
  filter["attributes"]["friendly_name"] = true;

  Stream& st = http.getStream();
  int c;
  while ((c = st.read()) != -1 && c != '[') {}
  if (c != '[') return bad("Respuesta vacia");

  String likelyList, restList;
  count = 0;
  bool tooMany = false;
  for (;;) {
    while ((c = st.peek()) == ',' || c == ' ' || c == '\n' || c == '\r' || c == '\t') st.read();
    if (c == -1 || c == ']') break;
    JsonDocument e;
    DeserializationError de = deserializeJson(e, st, DeserializationOption::Filter(filter));
    if (de) return bad(String("JSON: ") + de.c_str());
    const char* id = e["entity_id"] | "";
    const char* state = e["state"] | "";
    const char* unit = e["attributes"]["unit_of_measurement"] | "";
    bool candidate = !strncmp(id, "sensor.", 7) || !strncmp(id, "input_number.", 13) || !strncmp(id, "number.", 7);
    if (!candidate || !numeric(state)) continue;
    if (kind == "soc" && !battery_view::isPercentUnit(unit)) continue;
    if ((kind == "power" || kind == "solar") && !battery_view::isPowerUnit(unit)) continue;
    if (count >= 300) {
      tooMany = true;
      continue;
    }
    bool likely = strstr(id, "batter") || strstr(id, "soc") || strstr(id, "power") || strstr(id, "solar") ||
                  strstr(id, "grid") || strstr(id, "inverter");
    JsonDocument o;
    o["id"] = id;
    o["name"] = e["attributes"]["friendly_name"] | id;
    o["state"] = state;
    o["unit"] = unit;
    String& dst = likely ? likelyList : restList;
    if (dst.length()) dst += ',';
    serializeJson(o, dst);
    count++;
  }
  http.end();
  (void)tooMany;
  json = "[" + likelyList + (likelyList.length() && restList.length() ? "," : "") + restList + "]";
  return true;
}

// POST /api/template: Home Assistant renders a Jinja template (it knows the device registry; REST states do not).
static bool renderTemplate(const String& url, const String& token, const String& tpl, String& out, String* err) {
  Http http;
  http.setTimeout(10000);
  http.useHTTP10(true);
  WiFiClient plain;
  String full = url + "/api/template";
  bool ok;
  ok = !full.startsWith("https://") && http.begin(plain, full);  // plain http only (LAN)
  if (!ok) {
    if (err) *err = "URL no valida";
    return false;
  }
  http.addHeader("Authorization", "Bearer " + token);
  http.addHeader("Content-Type", "application/json");
  JsonDocument body;
  body["template"] = tpl;
  String payload;
  serializeJson(body, payload);
  int code = http.POST(payload);
  if (code != 200) {
    if (err) *err = describe(code);
    http.end();
    return false;
  }
  out = http.getString();
  http.end();
  out.trim();
  if (!out.startsWith("[")) {
    if (err) *err = "Plantilla no valida";
    return false;
  }
  return true;
}

static const char* kNumericStates = "(states.sensor | list) + (states.number | list) + (states.input_number | list)";

bool devicesJson(const String& url, const String& token, String& json, String* err) {
  String tpl =
      "{% set ns = namespace(seen=[], out=[]) %}"
      "{% for s in " + String(kNumericStates) + " %}"
      "{% if s.state | is_number %}{% set d = device_id(s.entity_id) %}"
      "{% if d and d not in ns.seen %}{% set ns.seen = ns.seen + [d] %}"
      "{% set ns.out = ns.out + [{'id': d, 'name': device_attr(d,'name_by_user') or device_attr(d,'name') or d, "
      "'model': device_attr(d,'model') or ''}] %}"
      "{% endif %}{% endif %}{% endfor %}"
      "{{ ns.out | sort(attribute='name') | tojson }}";
  return renderTemplate(url, token, tpl, json, err);
}

bool deviceEntitiesJson(const String& url, const String& token, const String& deviceId, String& json, String* err) {
  bool none = deviceId == "none";
  if (!none) {  // a device id is a hex string: never let anything else into the template
    if (!deviceId.length() || deviceId.length() > 64) return false;
    for (char ch : deviceId)
      if (!isxdigit((unsigned char)ch)) return false;
  }
  String cond = none ? "device_id(s.entity_id) is none" : "device_id(s.entity_id) == '" + deviceId + "'";
  String tpl =
      "{% set ns = namespace(out=[]) %}"
      "{% for s in " + String(kNumericStates) + " %}"
      "{% if s.state | is_number and " + cond + " %}"
      "{% set ns.out = ns.out + [{'id': s.entity_id, 'name': s.name, 'state': s.state, "
      "'unit': s.attributes.unit_of_measurement or ''}] %}"
      "{% endif %}{% endfor %}"
      "{{ ns.out | sort(attribute='name') | tojson }}";
  return renderTemplate(url, token, tpl, json, err);
}

bool location(const String& url, const String& token, double& lat, double& lon) {
  JsonDocument filter;
  filter["latitude"] = true;
  filter["longitude"] = true;
  JsonDocument doc;
  if (get(url, token, "/api/config", doc, &filter) != 200) return false;
  if (!doc["latitude"].is<double>() || !doc["longitude"].is<double>()) return false;
  lat = doc["latitude"];
  lon = doc["longitude"];
  return true;
}

}  // namespace ha
