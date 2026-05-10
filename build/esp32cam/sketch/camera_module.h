#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\camera_module.h"
// ============================================================
//  camera_module.h
//  Camera initialisation and raw frame capture.
//  Algorithm logic is NOT here — keep capture and processing separate.
// ============================================================

#pragma once
#include "esp_camera.h"

// Initialise camera with settings from config.h
// Returns true on success, false on failure
bool camera_init();

// Get a single frame from the camera.
// Caller MUST call esp_camera_fb_return(fb) after use.
camera_fb_t* camera_capture();
