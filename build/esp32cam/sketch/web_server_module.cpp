#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\web_server_module.cpp"
// ============================================================
//  web_server_module.cpp
//  WiFi + HTTP routes + live inspection dashboard
// ============================================================

#include "web_server_module.h"

#include "algorithm.h"
#include "config.h"
#include "state.h"
#include "ui_page.h"

#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

WebServer server(SERVER_PORT);

// ============================================================
// Utilities
// ============================================================

static String jsonEsc(const String &s)
{
  String out;
  out.reserve(s.length() + 8);

  for (size_t i = 0; i < s.length(); i++) {
    const char c = s[i];

    if (c == '\\' || c == '"') {
      out += '\\';
    }

    out += c;
  }

  return out;
}

static void addNoCacheHeaders()
{
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Pragma", "no-cache");
  server.sendHeader("Expires", "0");
}

// ============================================================
// Routes
// ============================================================

static void handle_root()
{
  addNoCacheHeaders();
  server.send_P(200, "text/html", UI_PAGE);
}

// ------------------------------------------------------------

static void handle_capture()
{
  if (state.busy) {
    server.send(409, "text/plain", "System busy");
    return;
  }

  captureReference();

  server.send(200, "text/plain", "Reference captured");
}

// ------------------------------------------------------------

static void handle_test()
{
  if (state.busy) {
    server.send(409, "text/plain", "System busy");
    return;
  }

  runTest();

  server.send(200, "text/plain", "Test complete");
}

// ------------------------------------------------------------

static void handle_ref_image()
{
  addNoCacheHeaders();

  if (!state.ref_jpg || state.ref_len == 0) {
    server.send(404, "text/plain", "No reference image");
    return;
  }

  server.send_P(
    200,
    "image/jpeg",
    (const char*)state.ref_jpg,
    state.ref_len
  );
}

// ------------------------------------------------------------

static void handle_test_image()
{
  addNoCacheHeaders();

  if (!state.test_jpg || state.test_len == 0) {
    server.send(404, "text/plain", "No test image");
    return;
  }

  server.send_P(
    200,
    "image/jpeg",
    (const char*)state.test_jpg,
    state.test_len
  );
}

// ------------------------------------------------------------

static void handle_diff_image()
{
  addNoCacheHeaders();

  if (!state.diff_jpg || state.diff_len == 0) {
    server.send(404, "text/plain", "No diff image");
    return;
  }

  server.send_P(
    200,
    "image/jpeg",
    (const char*)state.diff_jpg,
    state.diff_len
  );
}

// ------------------------------------------------------------

static void handle_status()
{
  String json = "{";

  json += "\"result\":\"" +
          jsonEsc(state.latest_result) + "\",";

  json += "\"log\":\"" +
          jsonEsc(state.log_message) + "\",";

  json += "\"upload\":\"" +
          jsonEsc(state.upload_status) + "\",";

  json += "\"event_url\":\"" +
          jsonEsc(state.last_event_url) + "\",";

  json += "\"diff\":" +
          String(state.last_diff) + ",";

  json += "\"ref_ready\":" +
          String(state.reference_ready ? "true" : "false") + ",";

  json += "\"busy\":" +
          String(state.busy ? "true" : "false") + ",";

  json += "\"threshold\":" +
          String(CHANGE_COUNT_THRESHOLD) + ",";

  json += "\"pixel_threshold\":" +
          String(PIXEL_DIFF_THRESHOLD) + ",";

  json += "\"roi_size\":" +
          String(ROI_SIZE) + ",";

  json += "\"max_diff\":" +
          String(ROI_SIZE * ROI_SIZE);

  json += "}";

  addNoCacheHeaders();

  server.sendHeader("Access-Control-Allow-Origin", "*");

  server.send(
    200,
    "application/json",
    json
  );
}

// ============================================================
// WiFi + Server Init
// ============================================================

void wifi_and_server_init()
{
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("[WIFI] Connecting");

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 40) {

    delay(500);
    Serial.print(".");

    attempts++;
  }

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("\n[WIFI] Connection failed");

    while (1) {
      delay(1000);
    }
  }

  Serial.println();
  Serial.print("[WIFI] Connected. IP: ");
  Serial.println(WiFi.localIP());

  Serial.printf(
    "[WIFI] Dashboard: http://%s\n",
    WiFi.localIP().toString().c_str()
  );

  // ----------------------------------------------------------
  // Routes
  // ----------------------------------------------------------

  server.on("/",         handle_root);

  server.on("/capture",  HTTP_GET, handle_capture);
  server.on("/test",     HTTP_GET, handle_test);

  server.on("/ref.jpg",  HTTP_GET, handle_ref_image);
  server.on("/test.jpg", HTTP_GET, handle_test_image);
  server.on("/diff.jpg", HTTP_GET, handle_diff_image);

  server.on("/status",   HTTP_GET, handle_status);

  server.begin();

  Serial.printf(
    "[WEB] Server started on port %d\n",
    SERVER_PORT
  );
}

// ============================================================

void server_handle_clients()
{
  server.handleClient();
}