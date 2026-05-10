#include <Arduino.h>
#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\ESP32_Inspection_System.ino"
// ============================================================
//  ESP32_Inspection_System.ino
//  Entry point — delegates to modules.
//  Do NOT put logic here; keep it minimal.
// ============================================================

#include "config.h"
#include "camera_module.h"
#include "algorithm.h"
#include "upload_module.h"
#include "web_server_module.h"
#include "state.h"

#line 14 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\ESP32_Inspection_System.ino"
void setup();
#line 39 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\ESP32_Inspection_System.ino"
void loop();
#line 14 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\ESP32_Inspection_System.ino"
void setup()
{
  Serial.begin(115200);
  delay(1000);
  Serial.println("[BOOT] Starting ESP32 Inspection System");

  // Allocate shared ROI buffers
  state.reference_roi = (uint8_t*)malloc(ROI_SIZE * ROI_SIZE);
  state.temp_roi      = (uint8_t*)malloc(ROI_SIZE * ROI_SIZE);

  if (!state.reference_roi || !state.temp_roi) {
    Serial.println("[ERROR] Memory allocation failed");
    while (1);
  }

  if (!camera_init()) {
    Serial.println("[ERROR] Camera init failed");
    while (1);
  }

  wifi_and_server_init();

  Serial.println("[BOOT] System ready");
}

void loop()
{
  server_handle_clients();
}

