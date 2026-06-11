// ============================================================
//  config.h
//  Single place for ALL tunable parameters.
//  Change values here only — never scatter magic numbers.
// ============================================================

#pragma once

// ----- WiFi -----
#define WIFI_SSID     "kazimnetwork"
#define WIFI_PASSWORD "12345678"

// ----- Camera resolution -----
// FRAMESIZE_QQVGA = 160x120 (fast, low memory)
// FRAMESIZE_QVGA  = 320x240 (better quality, slower)
#define CAMERA_FRAME_SIZE   FRAMESIZE_QQVGA
#define CAMERA_JPEG_QUALITY 15            // 0=best, 63=worst (for frame2jpg)
#define CAMERA_XCLK_FREQ    20000000

// ----- ROI (Region of Interest) -----
// Centered square crop from the captured frame
#define ROI_SIZE 100                      // pixels — width and height of square ROI

// ----- Algorithm thresholds (tune these for your metal plates) -----
#define PIXEL_DIFF_THRESHOLD    60        // per-pixel abs diff to count as "changed"
#define CHANGE_COUNT_THRESHOLD  1000      // total changed pixels before flagging defect
#define REF_FRAMES              5         // frames averaged together for the reference
#define TEST_FRAMES             3         // frames averaged together for each test

// ----- Web server -----
#define SERVER_PORT 80

// ----- Defect upload backend -----
// Example: "http://192.168.1.50:8080" for local testing,
// or your public cloud URL later.
// ----- Defect upload backend -----
// Example: "g" for local testing,
// or your public cloud URL later.
#define DEVICE_ID         "esp32-cam-01"
#define CLOUD_UPLOAD_URL  "http://10.23.8.50:8080"
#define ENABLE_CLOUD_UPLOAD true