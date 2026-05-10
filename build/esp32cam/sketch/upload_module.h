#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\upload_module.h"
// ============================================================
//  upload_module.h
//  Defect event upload helpers.
//  Sends detected failures to a backend service for remote viewing.
// ============================================================

#pragma once

// Upload the current defect event to the configured backend.
// Returns true when the backend accepted the event and images.
bool uploadDefectEvent();
