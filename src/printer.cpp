#include "printer.h"
#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// A number, whether the printer sent it as a number or as text.
static bool number(JsonVariantConst v, float& out) {
  if (v.is<float>()) {
    out = v.as<float>();
    return true;
  }
  if (v.is<const char*>() && v.as<const char*>()[0]) {
    out = atof(v.as<const char*>());
    return true;
  }
  return false;
}

template <size_t N>
static void text(char (&dst)[N], JsonVariantConst v) {
  if (v.is<const char*>()) snprintf(dst, N, "%s", v.as<const char*>());
}

static void setInt(int& dst, JsonVariantConst v) {
  float f;
  if (number(v, f)) dst = (int)lroundf(f);
}

static void setFloat(float& dst, JsonVariantConst v) {
  float f;
  if (number(v, f)) dst = f;
}

// Fan speeds come as 0 to 15.
static void setFan(int& dst, JsonVariantConst v) {
  float f;
  if (number(v, f)) dst = (int)lroundf(f * 100 / 15);
}

// "RRGGBBAA" -> 0xRRGGBB
static uint32_t colourOf(const char* hex) {
  char six[7] = "";
  strncpy(six, hex, 6);
  return (uint32_t)strtoul(six, nullptr, 16);
}

bool parsePrinterReport(const char* json, size_t len, PrinterState& st) {
  static JsonDocument filter;
  static bool built = false;
  if (!built) {
    built = true;
    JsonObject p = filter["print"].to<JsonObject>();
    for (const char* key : { "gcode_state", "mc_percent", "mc_remaining_time", "layer_num", "total_layer_num",
                             "subtask_name", "gcode_file", "nozzle_temper", "nozzle_target_temper",
                             "bed_temper", "bed_target_temper", "spd_lvl", "cooling_fan_speed",
                             "big_fan1_speed", "heatbreak_fan_speed", "wifi_signal", "nozzle_diameter",
                             "print_error" })
      p[key] = true;
    JsonObject ams = p["ams"].to<JsonObject>();
    ams["tray_now"] = true;
    ams["tray_exist_bits"] = true;
    JsonObject unit = ams["ams"][0].to<JsonObject>();
    for (const char* key : { "id", "humidity", "temp" }) unit[key] = true;
    JsonObject tray = unit["tray"][0].to<JsonObject>();
    JsonObject ext = p["vt_tray"].to<JsonObject>();
    for (const char* key : { "id", "tray_type", "tray_color", "tray_sub_brands", "remain" }) {
      tray[key] = true;
      ext[key] = true;
    }
  }

  JsonDocument doc;
  if (deserializeJson(doc, json, len, DeserializationOption::Filter(filter))) return false;
  JsonObjectConst p = doc["print"];
  if (p.isNull()) return false;

  text(st.state, p["gcode_state"]);
  setInt(st.percent, p["mc_percent"]);
  setInt(st.remainingMin, p["mc_remaining_time"]);
  setInt(st.layer, p["layer_num"]);
  setInt(st.totalLayers, p["total_layer_num"]);
  text(st.job, p["subtask_name"]);
  if (!st.job[0]) text(st.job, p["gcode_file"]);
  setFloat(st.nozzle, p["nozzle_temper"]);
  setFloat(st.nozzleTarget, p["nozzle_target_temper"]);
  setFloat(st.bed, p["bed_temper"]);
  setFloat(st.bedTarget, p["bed_target_temper"]);
  setFloat(st.nozzleDia, p["nozzle_diameter"]);
  setInt(st.speedLevel, p["spd_lvl"]);
  setFan(st.fanPart, p["cooling_fan_speed"]);
  setFan(st.fanAux, p["big_fan1_speed"]);
  setFan(st.fanHeatbreak, p["heatbreak_fan_speed"]);
  setInt(st.printError, p["print_error"]);
  const char* wifi = p["wifi_signal"] | "";
  if (wifi[0]) st.wifiDbm = atoi(wifi);

  JsonObjectConst ams = p["ams"];
  if (!ams.isNull()) {
    setInt(st.trayNow, ams["tray_now"]);
    const char* bits = ams["tray_exist_bits"] | "";
    if (bits[0]) st.existBits = (int)strtol(bits, nullptr, 16);
    for (JsonObjectConst unit : ams["ams"].as<JsonArrayConst>()) {
      if (atoi(unit["id"] | "0") != 0) continue;          // the A1 has a single AMS lite
      float v;
      if (number(unit["humidity"], v)) st.amsHumidity = (int)v;
      if (number(unit["temp"], v)) st.amsTemp = v;
      for (JsonObjectConst t : unit["tray"].as<JsonArrayConst>()) {
        int id = atoi(t["id"] | "-1");
        if (id < 0 || id > 3) continue;
        AmsSlot& s = st.slots[id];
        text(s.type, t["tray_type"]);
        text(s.brand, t["tray_sub_brands"]);
        const char* colour = t["tray_color"] | "";
        if (strlen(colour) >= 6) s.rgb = colourOf(colour);
        setInt(s.remain, t["remain"]);
      }
    }
    for (int i = 0; i < 4; i++)
      st.slots[i].present = st.existBits >= 0 ? ((st.existBits >> i) & 1) != 0 : st.slots[i].type[0] != 0;
  }

  JsonObjectConst vt = p["vt_tray"];
  if (!vt.isNull()) {
    text(st.external.type, vt["tray_type"]);
    text(st.external.brand, vt["tray_sub_brands"]);
    const char* colour = vt["tray_color"] | "";
    if (strlen(colour) >= 6) st.external.rgb = colourOf(colour);
    setInt(st.external.remain, vt["remain"]);
    st.external.present = st.external.type[0] != 0;
  }
  return true;
}

#ifdef ARDUINO
#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "settings.h"

static constexpr uint32_t VIEW_GRACE_MS = 20000, RETRY_MS = 8000, REFRESH_MS = 60000;

static PrinterState state;          // written only by the printer task, under `lock`
static SemaphoreHandle_t lock;
static volatile uint32_t lastViewMs = 0;
static volatile bool everViewed = false;
static char hostText[40], codeText[12], reportTopic[48], requestTopic[48];

static bool complete(const Options& o) { return o.printerIp[0] && o.printerSerial[0] && o.printerCode[0]; }

bool printerConfigured() { return complete(optionsNow()); }

static void setStatus(bool connected, const char* msg) {
  xSemaphoreTake(lock, portMAX_DELAY);
  state.connected = connected;
  snprintf(state.status, sizeof state.status, "%s", msg);
  xSemaphoreGive(lock);
}

static void onMessage(char*, uint8_t* payload, unsigned int len) {
  PrinterState s = state;           // this task is the only writer, so no lock to read
  if (!parsePrinterReport((const char*)payload, len, s)) return;
  s.valid = true;
  s.updatedMs = millis();
  xSemaphoreTake(lock, portMAX_DELAY);
  state = s;
  xSemaphoreGive(lock);
}

static void askForEverything(PubSubClient& mqtt) {
  mqtt.publish(requestTopic, R"({"pushing":{"sequence_id":"1","command":"pushall","version":1,"push_target":1}})");
}

static void printerTask(void*) {
  WiFiClientSecure net;
  net.setInsecure();                // the printer uses its own certificate
  PubSubClient mqtt(net);
  mqtt.setBufferSize(32768);        // a full status report is large
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
  mqtt.setCallback(onMessage);
  Options cur;                      // the printer details in use
  bool haveCur = false, tried = false;
  uint32_t triedMs = 0, askedMs = 0;

  for (;;) {
    Options o = optionsNow();
    if (!haveCur || strcmp(o.printerIp, cur.printerIp) || strcmp(o.printerSerial, cur.printerSerial) ||
        strcmp(o.printerCode, cur.printerCode)) {
      haveCur = true;                // the details were changed on the screen: start afresh
      cur = o;
      if (mqtt.connected()) mqtt.disconnect();
      net.stop();
      snprintf(hostText, sizeof hostText, "%s", o.printerIp);
      snprintf(codeText, sizeof codeText, "%s", o.printerCode);
      snprintf(reportTopic, sizeof reportTopic, "device/%s/report", o.printerSerial);
      snprintf(requestTopic, sizeof requestTopic, "device/%s/request", o.printerSerial);
      mqtt.setServer(hostText, 8883);
      tried = false;
      xSemaphoreTake(lock, portMAX_DELAY);
      state = PrinterState();
      snprintf(state.status, sizeof state.status, "Connecting to printer");
      xSemaphoreGive(lock);
    }

    bool want = complete(o) && everViewed && millis() - lastViewMs < VIEW_GRACE_MS;
    if (!want) {
      if (mqtt.connected()) mqtt.disconnect();
      net.stop();
      if (state.connected) setStatus(false, "");
      tried = false;
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (WiFi.status() != WL_CONNECTED) {
      setStatus(false, "Wi-Fi not connected");
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!mqtt.connected()) {
      if (state.connected) setStatus(false, "Connection lost, retrying");
      if (tried && millis() - triedMs < RETRY_MS) {
        vTaskDelay(pdMS_TO_TICKS(200));
        continue;
      }
      tried = true;
      triedMs = millis();
      if (!state.status[0]) setStatus(false, "Connecting to printer");
      char id[24];
      snprintf(id, sizeof id, "radar-%08x", (unsigned)esp_random());
      if (mqtt.connect(id, "bblp", codeText)) {
        mqtt.subscribe(reportTopic);
        askForEverything(mqtt);
        askedMs = millis();
        setStatus(true, "Connected");
      } else {
        int rc = mqtt.state();
        char msg[48];
        if (rc == 4 || rc == 5) snprintf(msg, sizeof msg, "Wrong access code");
        else if (rc == -2) snprintf(msg, sizeof msg, "Cannot reach printer: check the IP");
        else snprintf(msg, sizeof msg, "Connection failed (%d)", rc);
        setStatus(false, msg);
        Serial.printf("printer: MQTT connect failed, state %d\n", rc);
      }
      continue;
    }
    mqtt.loop();
    if (millis() - askedMs > REFRESH_MS) {      // keeps every field fresh, not only the changed ones
      askForEverything(mqtt);
      askedMs = millis();
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void printerBegin() {
  lock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(printerTask, "printer", 16384, nullptr, 1, nullptr, 0);
}

PrinterState printerNow() {
  PrinterState s;
  if (!lock || !printerConfigured()) return s;
  lastViewMs = millis();
  everViewed = true;
  xSemaphoreTake(lock, portMAX_DELAY);
  s = state;
  xSemaphoreGive(lock);
  s.configured = true;
  return s;
}
#endif
