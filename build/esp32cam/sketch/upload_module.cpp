#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\upload_module.cpp"
// ============================================================
//  upload_module.cpp
//  ESP32 defect upload pipeline
//
//  Compatible with current Node.js backend:
//
//   POST /api/events/start
//   POST /api/events/:id/diff.jpg
//   POST /api/events/:id/complete
//
// ============================================================

#include "upload_module.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>

#include "config.h"
#include "state.h"

static constexpr uint32_t HTTP_TIMEOUT_MS = 5000;

static String trimTrailingSlash(String value)
{
  while (value.endsWith("/")) {
    value.remove(value.length() - 1);
  }
  return value;
}

static String jsonEscape(const String &input)
{
  String escaped;
  escaped.reserve(input.length() + 8);

  for (size_t i = 0; i < input.length(); i++) {
    const char c = input[i];

    if (c == '\\' || c == '"') {
      escaped += '\\';
    }

    escaped += c;
  }

  return escaped;
}

// ============================================================
// POST JSON helper
// ============================================================

static bool postJson(
  const String &url,
  const String &json,
  String &response)
{
  WiFiClient client;
  HTTPClient http;

  if (!http.begin(client, url)) {
    Serial.printf("[UPLOAD] JSON begin failed: %s\n", url.c_str());
    return false;
  }

  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setConnectTimeout(HTTP_TIMEOUT_MS);

  http.addHeader("Content-Type", "application/json");
  http.addHeader("Connection", "close");

  const int code =
    http.POST((uint8_t*)json.c_str(), json.length());

  if (code <= 0) {
    Serial.printf(
      "[UPLOAD] JSON POST failed: %s\n",
      http.errorToString(code).c_str()
    );

    http.end();
    return false;
  }

  response = http.getString();

  Serial.printf(
    "[UPLOAD] JSON POST %s -> %d\n",
    url.c_str(),
    code
  );

  http.end();

  return (code >= 200 && code < 300);
}

// ============================================================
// POST JPEG helper
// ============================================================

static bool postJpeg(
  const String &url,
  const uint8_t *data,
  size_t length,
  String &response)
{
  if (!data || length == 0) {
    Serial.println("[UPLOAD] Invalid JPEG buffer");
    return false;
  }

  WiFiClient client;
  HTTPClient http;

  if (!http.begin(client, url)) {
    Serial.printf("[UPLOAD] JPEG begin failed: %s\n", url.c_str());
    return false;
  }

  http.setTimeout(HTTP_TIMEOUT_MS);
  http.setConnectTimeout(HTTP_TIMEOUT_MS);

  http.addHeader("Content-Type", "image/jpeg");
  http.addHeader("Connection", "close");

  const int code =
    http.POST((uint8_t*)data, length);

  if (code <= 0) {

    Serial.printf(
      "[UPLOAD] JPEG POST failed: %s\n",
      http.errorToString(code).c_str()
    );

    http.end();
    return false;
  }

  response = http.getString();

  Serial.printf(
    "[UPLOAD] JPEG POST %s -> %d (%u bytes)\n",
    url.c_str(),
    code,
    (unsigned)length
  );

  http.end();

  return (code >= 200 && code < 300);
}

// ============================================================
// Extract value from backend JSON
// ============================================================

static String extractJsonValue(
  const String &json,
  const char *key)
{
  const String token =
    String("\"") + key + "\":\"";

  const int start = json.indexOf(token);

  if (start < 0) {
    return "";
  }

  const int valueStart = start + token.length();
  const int valueEnd = json.indexOf('"', valueStart);

  if (valueEnd < 0) {
    return "";
  }

  return json.substring(valueStart, valueEnd);
}

// ============================================================
// Main upload pipeline
// ============================================================

bool uploadDefectEvent()
{
  if (!ENABLE_CLOUD_UPLOAD) {

    state.upload_status =
      "Cloud upload disabled";

    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {

    state.upload_status =
      "WiFi disconnected";

    return false;
  }

  // Backend now only needs processed defect image
  if (!state.diff_jpg || state.diff_len == 0) {

    Serial.printf(
      "[UPLOAD] Invalid defect image buffer (ptr=%p len=%u)\n",
      state.diff_jpg,
      (unsigned)state.diff_len
    );

    state.upload_status =
      "Defect image unavailable";

    return false;
  }

  const String baseUrl =
    trimTrailingSlash(String(CLOUD_UPLOAD_URL));

  // ==========================================================
  // STEP 1 — CREATE EVENT
  // ==========================================================

  state.upload_status =
    "Creating cloud event...";

  String createBody = "{";

  createBody +=
    "\"deviceId\":\"" +
    jsonEscape(DEVICE_ID) +
    "\",";

  createBody +=
    "\"diff\":" +
    String(state.last_diff) +
    ",";

  createBody +=
    "\"result\":\"" +
    jsonEscape(state.latest_result) +
    "\",";

  createBody +=
    "\"threshold\":" +
    String(CHANGE_COUNT_THRESHOLD) +
    ",";

  createBody +=
    "\"roiSize\":" +
    String(ROI_SIZE) +
    ",";

  createBody +=
    "\"algorithm\":\"Pixel Differencing\"";

  createBody += "}";

  String createResponse;

  const String createUrl =
    baseUrl + "/api/events/start";

  Serial.printf(
    "[UPLOAD] Starting upload (defect=%u bytes)\n",
    (unsigned)state.diff_len
  );

  if (!postJson(
        createUrl,
        createBody,
        createResponse))
  {
    state.upload_status =
      "Create event failed";

    return false;
  }

  // ==========================================================
  // STEP 2 — EXTRACT EVENT ID
  // ==========================================================

  String eventId =
    extractJsonValue(createResponse, "eventId");

  if (eventId.isEmpty()) {

    eventId =
      extractJsonValue(createResponse, "event_id");
  }

  String eventUrl =
    extractJsonValue(createResponse, "eventUrl");

  if (eventUrl.isEmpty()) {

    eventUrl =
      extractJsonValue(createResponse, "event_url");
  }

  if (eventId.isEmpty()) {

    Serial.printf(
      "[UPLOAD] Invalid create response: %s\n",
      createResponse.c_str()
    );

    state.upload_status =
      "Invalid event ID";

    return false;
  }

  // ==========================================================
  // STEP 3 — UPLOAD DEFECT IMAGE
  // ==========================================================

  state.upload_status =
    "Uploading defect image...";

  String imageResponse;

  const String imageUrl =
    baseUrl +
    "/api/events/" +
    eventId +
    "/diff.jpg";

  if (!postJpeg(
        imageUrl,
        state.diff_jpg,
        state.diff_len,
        imageResponse))
  {
    state.upload_status =
      "Defect image upload failed";

    return false;
  }

  // ==========================================================
  // STEP 4 — FINALIZE EVENT
  // ==========================================================

  state.upload_status =
    "Finalizing upload...";

  String completeResponse;

  const String completeUrl =
    baseUrl +
    "/api/events/" +
    eventId +
    "/complete";

  if (!postJson(
        completeUrl,
        "{}",
        completeResponse))
  {
    state.upload_status =
      "Finalize upload failed";

    return false;
  }

  // ==========================================================
  // DONE
  // ==========================================================

  state.last_event_url = eventUrl;

  if (eventUrl.isEmpty()) {

    state.upload_status =
      "Cloud upload complete";

  } else {

    state.upload_status =
      "Cloud upload complete";
  }

  Serial.printf(
    "[UPLOAD] Event stored: %s\n",
    eventId.c_str()
  );

  return true;
}
