#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\state.h"
// ============================================================
//  state.h
//  Single shared state struct used by all modules.
//  No module owns its own globals — they all read/write here.
// ============================================================

#pragma once
#include <Arduino.h>

struct SystemState {
  // ROI buffers
  uint8_t *reference_roi = nullptr;
  uint8_t *temp_roi      = nullptr;

  // Flags
  bool reference_ready = false;
  bool busy = false;

  // Results (shown in UI)
  String latest_result = "Waiting...";
  String log_message   = "System ready";
  String upload_status = "Cloud upload idle";
  String last_event_url = "";
  int    last_diff     = 0;

  // JPEG image buffers for UI display
  uint8_t *ref_jpg  = nullptr;
  size_t   ref_len  = 0;

  uint8_t *test_jpg = nullptr;
  size_t   test_len = 0;

  uint8_t *diff_jpg = nullptr;
  size_t   diff_len = 0;
};

// One global instance, declared in state.cpp, externed everywhere
extern SystemState state;
