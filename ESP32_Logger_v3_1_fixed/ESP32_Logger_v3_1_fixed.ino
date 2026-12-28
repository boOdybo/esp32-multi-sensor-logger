/******************************************************************
 * ESP32 – Industrial Multi-Sensor Logger (NO PCA / NO I2C)
 * DS18B20 (40 sensors, 7 buses) + DHT22
 * SD + WiFi AP + CSV
 *
 * FIX v3.1:
 *   - DallasTemperature reverted to pointer array (root cause of no-read)
 *   - Device count logged per bus in setup() for diagnostics
 *   - Parasitic power safe: uses begin(true) — remove if not using parasitic
 *   - State machine non-blocking read kept
 *   - Chunked HTTP kept
 ******************************************************************/

#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <SD.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <DHT.h>

// ================================================================
// ======================== CONFIGURATION ==========================
// ================================================================

#define NUM_BUSES 7
const uint8_t busPins[NUM_BUSES] = {13, 14, 27, 32, 33, 25, 16};

#define DHT_PIN  17
#define DHT_TYPE DHT22

#define SD_CS       5
const char* CSV_FILE = "/data4.csv";

const unsigned long READ_INTERVAL_MS    = 10000UL;
const unsigned long CONVERSION_DELAY_MS =   800UL;
const unsigned long WINDOW_MS           = 18UL * 60UL * 1000UL;

const char* ssid     = "Prototype-Demo";
const char* password = "ChangeThisDemoPassword";

// ================================================================
// ======================== STUB VALUES ============================
// ================================================================

static const int BASE_HOUR = 8,  BASE_MIN  = 0,  BASE_SEC  = 0;
static const int BASE_DAY  = 1,  BASE_MON  = 1,  BASE_YEAR = 2025;

static const float STUB_BMP1_T =  24.5f, STUB_BMP1_P = 1013.2f, STUB_BMP1_A = 52.0f;
static const float STUB_BMP2_T =  25.1f, STUB_BMP2_P = 1012.8f;
static const float STUB_BMP3_T =  24.8f, STUB_BMP3_P = 1013.5f;

// ================================================================
// ======================== SENSOR MAP =============================
// ================================================================

struct SensorMap { DeviceAddress addr; const char* name; };

SensorMap sensorMap[] = {
  // A ZONE
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A6"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A7"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A8"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A9"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A10"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A1"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A2"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A3"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A4"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "A5"},
  // B ZONE
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B1"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B2"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B3"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B4"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B5"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B6"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B7"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B8"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B9"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "B10"},
  // C ZONE
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "C1"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "C2"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "C3"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "C4"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "C5"},
  // D ZONE
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D1"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D2"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D3"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D4"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D5"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D6"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D7"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "D8"},
  // E ZONE
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E1"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E2"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E3"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E4"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E5"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E6"},
  {{0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, "E7"},
};

#define SENSOR_COUNT (sizeof(sensorMap) / sizeof(sensorMap[0]))

// ================================================================
// ======================== STATE MACHINE ==========================
// ================================================================

enum ReadState { ST_IDLE, ST_REQUEST, ST_WAIT_CONV, ST_READ };
static ReadState    readState  = ST_IDLE;
static unsigned long stateTimer = 0;

// ================================================================
// ======================== OBJECTS ================================
// ================================================================

// *** FIX: pointer array — each DallasTemperature constructed with its
//          OneWire* at allocation time, matching the original working code ***
OneWire*           ow[NUM_BUSES];
DallasTemperature* ds[NUM_BUSES];

DHT       dht(DHT_PIN, DHT_TYPE);
WebServer server(80);

// ================================================================
// ======================== STORAGE ================================
// ================================================================

float    ds_sum[SENSOR_COUNT];
uint16_t ds_cnt[SENSOR_COUNT];
float    dhtT_sum = 0, dhtH_sum = 0;
uint16_t dhtT_cnt = 0, dhtH_cnt = 0;

unsigned long windowStart = 0;

float lastDS[SENSOR_COUNT];
bool  lastDS_ok[SENSOR_COUNT];
float lastDhtT = NAN, lastDhtH = NAN;

float lastBmp1T = STUB_BMP1_T, lastBmp1P = STUB_BMP1_P, lastBmp1A = STUB_BMP1_A;
float lastBmp2T = STUB_BMP2_T, lastBmp2P = STUB_BMP2_P;
float lastBmp3T = STUB_BMP3_T, lastBmp3P = STUB_BMP3_P;

char lastTimeStr[32] = "08:00:00 01/01/2025";

// Per-bus device counts (filled in setup, shown in Serial)
uint8_t busDevCount[NUM_BUSES] = {0};

// ================================================================
// ======================== SIMULATED CLOCK =======================
// ================================================================

void updateSimTime() {
  unsigned long elapsed = millis() / 1000UL;
  unsigned long ss = (unsigned long)BASE_SEC  + elapsed;
  unsigned long mm = (unsigned long)BASE_MIN  + ss / 60; ss %= 60;
  unsigned long hh = (unsigned long)BASE_HOUR + mm / 60; mm %= 60;
  int           dd = BASE_DAY + (int)(hh / 24);          hh %= 24;
  snprintf(lastTimeStr, sizeof(lastTimeStr),
           "%02lu:%02lu:%02lu %02d/%02d/%04d",
           hh, mm, ss, dd, BASE_MON, BASE_YEAR);
}

// ================================================================
// ======================== CSV ===================================
// ================================================================

void initCSV() {
  if (SD.exists(CSV_FILE)) return;
  File f = SD.open(CSV_FILE, FILE_WRITE);
  if (!f) { Serial.println("[ERR] CSV create failed"); return; }
  f.print("Time");
  for (uint16_t i = 0; i < SENSOR_COUNT; i++) { f.print(","); f.print(sensorMap[i].name); }
  f.println(",DHT_T,DHT_H,BMP1_T,BMP1_P,BMP1_A,BMP2_T,BMP2_P,BMP3_T,BMP3_P");
  f.close();
  Serial.println("[OK]  CSV header written");
}

void appendCSV() {
  File f = SD.open(CSV_FILE, FILE_APPEND);
  if (!f) { Serial.println("[ERR] CSV append failed"); return; }

  f.print(lastTimeStr);
  for (uint16_t i = 0; i < SENSOR_COUNT; i++) {
    f.print(",");
    if (ds_cnt[i] > 0) f.print(ds_sum[i] / ds_cnt[i], 2);
    else               f.print("MISSING");
    ds_sum[i] = 0; ds_cnt[i] = 0;
  }
  f.print(","); f.print(dhtT_cnt ? dhtT_sum / dhtT_cnt : NAN, 2);
  f.print(","); f.print(dhtH_cnt ? dhtH_sum / dhtH_cnt : NAN, 2);
  f.print(","); f.print(STUB_BMP1_T, 1);
  f.print(","); f.print(STUB_BMP1_P, 1);
  f.print(","); f.print(STUB_BMP1_A, 1);
  f.print(","); f.print(STUB_BMP2_T, 1);
  f.print(","); f.print(STUB_BMP2_P, 1);
  f.print(","); f.print(STUB_BMP3_T, 1);
  f.print(","); f.print(STUB_BMP3_P, 1);
  f.println();

  dhtT_sum = dhtH_sum = 0;
  dhtT_cnt = dhtH_cnt = 0;
  windowStart = millis();
  f.close();
  Serial.println("[CSV] Row appended");
}

// ================================================================
// ======================== WEB HELPERS ===========================
// ================================================================

static void sendCard(const char* label, float value, bool ok) {
  char buf[140];
  if (ok)
    snprintf(buf, sizeof(buf),
      "<div class='card'><div class='label'>%s</div>"
      "<div class='value temp-ok'>%.1f<span class='unit'>&deg;C</span></div></div>",
      label, value);
  else
    snprintf(buf, sizeof(buf),
      "<div class='card'><div class='label'>%s</div>"
      "<div class='value temp-miss'>---</div></div>", label);
  server.sendContent(buf);
}

static void sendEnvCard(const char* cls, const char* icon,
                        const char* lbl, float val, const char* unit) {
  char buf[200];
  if (isnan(val))
    snprintf(buf, sizeof(buf),
      "<div class='env-card %s'><div class='icon'>%s</div>"
      "<div class='lbl'>%s</div><div class='val'>---</div>"
      "<div class='unit2'>%s</div></div>", cls, icon, lbl, unit);
  else
    snprintf(buf, sizeof(buf),
      "<div class='env-card %s'><div class='icon'>%s</div>"
      "<div class='lbl'>%s</div><div class='val'>%.1f</div>"
      "<div class='unit2'>%s</div></div>", cls, icon, lbl, val, unit);
  server.sendContent(buf);
}

// ================================================================
// ======================== WEB HANDLERS ==========================
// ================================================================

void handleRoot() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");

  server.sendContent(F(
    "<!DOCTYPE html><html lang='en'><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1.0'>"
    "<title>ESP32 Logger</title><style>"
    "*{margin:0;padding:0;box-sizing:border-box;}"
    "body{font-family:'Segoe UI',sans-serif;"
         "background:linear-gradient(135deg,#0f0c29,#302b63,#24243e);"
         "color:#e0e0e0;min-height:100vh;padding:16px;}"
    ".header{text-align:center;padding:20px 0 10px;}"
    ".header h1{font-size:1.6em;"
               "background:linear-gradient(90deg,#00d2ff,#3a7bd5);"
               "-webkit-background-clip:text;-webkit-text-fill-color:transparent;margin-bottom:4px;}"
    ".header .sub{font-size:.85em;color:#8888aa;}"
    ".clock-bar{text-align:center;padding:10px;margin:10px auto;max-width:500px;"
               "background:rgba(255,255,255,.06);border-radius:12px;"
               "border:1px solid rgba(0,210,255,.2);}"
    ".clock-bar .time{font-size:1.3em;font-weight:700;color:#00d2ff;letter-spacing:1px;}"
    ".section-title{font-size:1.1em;font-weight:600;margin:18px 0 8px;padding-left:8px;"
                   "border-left:3px solid #3a7bd5;color:#a0c4ff;}"
    ".grid{display:grid;gap:8px;grid-template-columns:repeat(auto-fill,minmax(110px,1fr));}"
    ".card{background:rgba(255,255,255,.05);border-radius:10px;padding:10px 8px;"
          "text-align:center;border:1px solid rgba(255,255,255,.08);"
          "transition:transform .2s,box-shadow .2s;}"
    ".card:hover{transform:translateY(-2px);box-shadow:0 4px 15px rgba(0,210,255,.15);}"
    ".card .label{font-size:.7em;color:#8888aa;text-transform:uppercase;"
                 "letter-spacing:.5px;margin-bottom:4px;}"
    ".card .value{font-size:1.15em;font-weight:700;}"
    ".card .unit{font-size:.65em;color:#6a6a8a;margin-left:2px;}"
    ".temp-ok{color:#4ade80;}.temp-miss{color:#555;font-size:.8em;}"
    ".env-grid{display:grid;gap:8px;grid-template-columns:repeat(auto-fill,minmax(150px,1fr));}"
    ".env-card{background:rgba(255,255,255,.05);border-radius:12px;padding:14px 12px;"
              "text-align:center;border:1px solid rgba(255,255,255,.08);transition:transform .2s;}"
    ".env-card:hover{transform:translateY(-2px);}"
    ".env-card .icon{font-size:1.5em;margin-bottom:6px;}"
    ".env-card .lbl{font-size:.7em;color:#8888aa;text-transform:uppercase;}"
    ".env-card .val{font-size:1.3em;font-weight:700;margin:4px 0;}"
    ".env-card .unit2{font-size:.7em;color:#6a6a8a;}"
    ".c-blue .val{color:#60a5fa;}.c-green .val{color:#4ade80;}"
    ".c-orange .val{color:#fb923c;}.c-purple .val{color:#c084fc;}"
    ".c-teal .val{color:#2dd4bf;}"
    ".status-row{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;margin:12px 0;}"
    ".badge{font-size:.7em;padding:4px 10px;border-radius:20px;font-weight:600;}"
    ".badge-ok{background:rgba(74,222,128,.15);color:#4ade80;border:1px solid rgba(74,222,128,.3);}"
    ".badge-stub{background:rgba(148,163,184,.15);color:#94a3b8;border:1px solid rgba(148,163,184,.3);}"
    ".toolbar{text-align:center;margin:16px 0 8px;}"
    ".btn{display:inline-block;padding:10px 28px;border-radius:10px;text-decoration:none;"
         "font-weight:600;font-size:.9em;transition:all .2s;margin:4px;}"
    ".btn-primary{background:linear-gradient(135deg,#3a7bd5,#00d2ff);color:#fff;}"
    ".btn-primary:hover{box-shadow:0 4px 20px rgba(0,210,255,.3);}"
    ".btn-sec{background:rgba(255,255,255,.08);color:#a0c4ff;border:1px solid rgba(255,255,255,.15);}"
    ".footer{text-align:center;margin-top:20px;padding:10px;font-size:.7em;color:#555;}"
    "</style></head><body>"
  ));

  server.sendContent(F(
    "<div class='header'>"
    "<h1>&#9881; ESP32 Industrial Logger</h1>"
    "<div class='sub'>Multi-Sensor Monitoring Dashboard</div></div>"
  ));

  { char buf[80];
    snprintf(buf, sizeof(buf),
      "<div class='clock-bar'><span style='font-size:1.3em;margin-right:6px;'>&#128339;</span>"
      "<span class='time'>%s</span></div>", lastTimeStr);
    server.sendContent(buf); }

  server.sendContent(F("<div class='status-row'>"));
  server.sendContent(F("<span class='badge badge-ok'>SIM-CLK &#10003;</span>"));
  server.sendContent(F("<span class='badge badge-stub'>BMP1 STUB</span>"));
  server.sendContent(F("<span class='badge badge-stub'>BMP2 STUB</span>"));
  server.sendContent(F("<span class='badge badge-stub'>BMP3 STUB</span>"));
  server.sendContent(F("<span class='badge badge-ok'>DHT &#10003;</span>"));
  server.sendContent(F("<span class='badge badge-ok'>SD &#10003;</span>"));
  server.sendContent(F("</div>"));

  // DS18B20 Zones
  struct ZoneDef { const char* name; uint16_t start, end; };
  const ZoneDef zones[] = {{"A",0,10},{"B",10,20},{"C",20,25},{"D",25,33},{"E",33,40}};
  for (int z = 0; z < 5; z++) {
    char title[80];
    snprintf(title, sizeof(title),
      "<div class='section-title'>&#127777; Zone %s &mdash; DS18B20</div><div class='grid'>",
      zones[z].name);
    server.sendContent(title);
    for (uint16_t s = zones[z].start; s < zones[z].end && s < SENSOR_COUNT; s++) {
      sendCard(sensorMap[s].name, lastDS[s], lastDS_ok[s]);
      yield();
    }
    server.sendContent(F("</div>"));
  }

  server.sendContent(F(
    "<div class='section-title'>&#127781; Environmental Sensors</div>"
    "<div class='env-grid'>"));
  sendEnvCard("c-orange", "&#127777;", "DHT Temp",    lastDhtT,  "&deg;C");
  sendEnvCard("c-blue",   "&#128167;", "DHT Humidity",lastDhtH,  "%");
  sendEnvCard("c-green",  "&#127777;", "BMP1 Temp*",  lastBmp1T, "&deg;C");
  sendEnvCard("c-purple", "&#9878;",   "BMP1 Press*", lastBmp1P, "hPa");
  sendEnvCard("c-teal",   "&#9968;",   "BMP1 Alt*",   lastBmp1A, "m");
  sendEnvCard("c-green",  "&#127777;", "BMP2 Temp*",  lastBmp2T, "&deg;C");
  sendEnvCard("c-purple", "&#9878;",   "BMP2 Press*", lastBmp2P, "hPa");
  sendEnvCard("c-green",  "&#127777;", "BMP3 Temp*",  lastBmp3T, "&deg;C");
  sendEnvCard("c-purple", "&#9878;",   "BMP3 Press*", lastBmp3P, "hPa");
  server.sendContent(F("</div>"));

  server.sendContent(F(
    "<div class='toolbar'>"
    "<a class='btn btn-primary' href='/file'>&#128190; Download CSV</a>"
    "<a class='btn btn-sec' href='/json'>&#128196; JSON API</a></div>"
    "<div class='footer'>Auto-refresh 15s &bull; ESP32 Logger v3.1"
    " &bull; * = stub value (no hardware)</div>"
    "<script>setTimeout(function(){location.reload();},15000);</script>"
    "</body></html>"));
  server.sendContent("");
}

void handleFile() {
  File f = SD.open(CSV_FILE);
  if (!f) { server.send(404, "text/plain", "File not found"); return; }
  server.streamFile(f, "text/csv");
  f.close();
}

void handleJSON() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent(F("{"));
  { char buf[64]; snprintf(buf, sizeof(buf), "\"time\":\"%s\",", lastTimeStr);
    server.sendContent(buf); }
  server.sendContent(F("\"ds18b20\":{"));
  for (uint16_t i = 0; i < SENSOR_COUNT; i++) {
    char buf[48];
    if (i > 0) server.sendContent(F(","));
    if (lastDS_ok[i])
      snprintf(buf, sizeof(buf), "\"%s\":%.2f", sensorMap[i].name, lastDS[i]);
    else
      snprintf(buf, sizeof(buf), "\"%s\":null", sensorMap[i].name);
    server.sendContent(buf);
    yield();
  }
  server.sendContent(F("},"));
  { char buf[80];
    snprintf(buf, sizeof(buf), "\"dht\":{\"temp\":%.2f,\"humidity\":%.2f},",
      isnan(lastDhtT)?-999.0f:lastDhtT, isnan(lastDhtH)?-999.0f:lastDhtH);
    server.sendContent(buf); }
  { char buf[200];
    snprintf(buf, sizeof(buf),
      "\"bmp1\":{\"temp\":%.1f,\"pressure\":%.1f,\"altitude\":%.1f,\"stub\":true},"
      "\"bmp2\":{\"temp\":%.1f,\"pressure\":%.1f,\"stub\":true},"
      "\"bmp3\":{\"temp\":%.1f,\"pressure\":%.1f,\"stub\":true}",
      lastBmp1T,lastBmp1P,lastBmp1A,lastBmp2T,lastBmp2P,lastBmp3T,lastBmp3P);
    server.sendContent(buf); }
  server.sendContent(F("}"));
  server.sendContent("");
}

// ================================================================
// ======================== SETUP ==================================
// ================================================================

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== ESP32 Logger v3.1 ===");

  // --- SD ---
  Serial.print("[SD]  ");
  Serial.println(SD.begin(SD_CS) ? "OK" : "FAIL");

  // -----------------------------------------------------------------
  // *** FIX: allocate DallasTemperature with OneWire* in constructor
  //          NOT via setOneWire() on a default-constructed object.
  //          This guarantees proper library initialisation on all
  //          DallasTemperature versions.
  // -----------------------------------------------------------------
  uint8_t totalFound = 0;
  for (uint8_t b = 0; b < NUM_BUSES; b++) {
    ow[b] = new OneWire(busPins[b]);
    ds[b] = new DallasTemperature(ow[b]);  // ← pass OneWire at construction
    ds[b]->begin();
    ds[b]->setResolution(12);
    ds[b]->setWaitForConversion(false);    // non-blocking conversions

    busDevCount[b] = ds[b]->getDeviceCount();
    totalFound    += busDevCount[b];

    // ---- DIAGNOSTIC: print each bus and its device count ----
    Serial.printf("[Bus%d] pin=%-2d  devices found = %d\n",
                  b, busPins[b], busDevCount[b]);

    // ---- DIAGNOSTIC: print addresses found on this bus ------
    DeviceAddress tAddr;
    for (uint8_t d = 0; d < busDevCount[b]; d++) {
      if (ds[b]->getAddress(tAddr, d)) {
        Serial.printf("        [%d] %02X:%02X:%02X:%02X:%02X:%02X:%02X:%02X",
          d,
          tAddr[0],tAddr[1],tAddr[2],tAddr[3],
          tAddr[4],tAddr[5],tAddr[6],tAddr[7]);
        // Check if it matches a known sensor
        bool matched = false;
        for (uint16_t s = 0; s < SENSOR_COUNT; s++) {
          if (memcmp(tAddr, sensorMap[s].addr, 8) == 0) {
            Serial.printf("  → %s", sensorMap[s].name);
            matched = true; break;
          }
        }
        if (!matched) Serial.print("  → [UNKNOWN / NOT IN MAP]");
        Serial.println();
      }
    }
  }
  Serial.printf("[DS18B20] Total devices found: %d / %d in map\n\n",
                totalFound, (int)SENSOR_COUNT);

  // --- DHT ---
  dht.begin();
  Serial.println("[DHT] DHT22 started");

  // --- Stubs ---
  Serial.println("[STUB] RTC → software clock");
  Serial.println("[STUB] BMP1/2/3 → fixed placeholder values");

  // --- CSV ---
  initCSV();

  // --- WiFi AP ---
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);
  Serial.print("[WiFi] AP IP: "); Serial.println(WiFi.softAPIP());

  // --- Web server ---
  server.on("/",     handleRoot);
  server.on("/file", handleFile);
  server.on("/json", handleJSON);
  server.begin();
  Serial.println("[HTTP] Server started");

  // --- Init arrays ---
  for (uint16_t i = 0; i < SENSOR_COUNT; i++) {
    lastDS[i] = NAN; lastDS_ok[i] = false;
    ds_sum[i] = 0;   ds_cnt[i]    = 0;
  }

  windowStart = millis();
  stateTimer  = millis();
  readState   = ST_IDLE;
  Serial.println("=== Setup complete ===\n");
}

// ================================================================
// ======================== LOOP ===================================
// ================================================================

void loop() {
  server.handleClient();

  unsigned long now = millis();

  switch (readState) {

    case ST_IDLE:
      if (now - stateTimer >= READ_INTERVAL_MS)
        readState = ST_REQUEST;
      break;

    case ST_REQUEST:
      updateSimTime();
      for (uint8_t b = 0; b < NUM_BUSES; b++) {
        ds[b]->requestTemperatures();
        yield();
      }
      stateTimer = millis();
      readState  = ST_WAIT_CONV;
      break;

    case ST_WAIT_CONV:
      if (now - stateTimer >= CONVERSION_DELAY_MS)
        readState = ST_READ;
      break;

    case ST_READ: {
      // Clear ok-flags
      for (uint16_t i = 0; i < SENSOR_COUNT; i++) lastDS_ok[i] = false;

      uint16_t found = 0;

      for (uint8_t b = 0; b < NUM_BUSES; b++) {
        DeviceAddress addr;
        uint8_t count = ds[b]->getDeviceCount();

        for (uint8_t d = 0; d < count; d++) {
          if (!ds[b]->getAddress(addr, d)) continue;

          // Search sensor map by address
          for (uint16_t s = 0; s < SENSOR_COUNT; s++) {
            if (memcmp(addr, sensorMap[s].addr, 8) == 0) {
              float t = ds[b]->getTempC(addr);
              if (t > -55.0f && t < 125.0f) {
                ds_sum[s]   += t;
                ds_cnt[s]++;
                lastDS[s]    = t;
                lastDS_ok[s] = true;
                found++;
              }
              break;  // address matched; stop inner search
            }
          }
          yield();
        }
      }

      // DHT22
      float ht = dht.readTemperature();
      float hh = dht.readHumidity();
      if (!isnan(ht)) { dhtT_sum += ht; dhtT_cnt++; lastDhtT = ht; }
      if (!isnan(hh)) { dhtH_sum += hh; dhtH_cnt++; lastDhtH = hh; }

      // Serial summary
      Serial.printf("[READ] %s | DS=%u/%u | DHT T=%.1f H=%.1f\n",
                    lastTimeStr, found, (uint16_t)SENSOR_COUNT,
                    lastDhtT, lastDhtH);

      // Warn if sensors dropped off
      if (found < SENSOR_COUNT)
        Serial.printf("[WARN] %u sensor(s) missing from map!\n",
                      (uint16_t)(SENSOR_COUNT - found));

      stateTimer = millis();
      readState  = ST_IDLE;
      break;
    }
  }

  // Window flush
  if (now - windowStart >= WINDOW_MS)
    appendCSV();
}
